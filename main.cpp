/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas, Aditya Miriyala, Khushal Lingamaneni, Koushik Cherukuri
Last Modified: 2026-12-08
**/

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include "BPlusTree.h"
#include "Checksum.h"
#include "Table.h"
#include "Transaction.h"
#include "WriteAheadLog.h"
using namespace std;

const int MAX_TABLES{10};
const int MAX_INDEXES{10};
const string DATA_FILE{"irondb.db"};
const string LOG_FILE{"irondb.wal"};
const string BACKUP_FILE{"irondb.db.bak"};
const string DAMAGED_FILE{"irondb.db.damaged"};
const string HISTORY_FILE{"irondb.history"};

// Keeps asking until the user enters a number. Returns false if input ends.
bool readInt(int& value) {
    while (!(cin >> value)) {
        if (cin.eof()) {
            return false;
        }
        cout << "Invalid input. Please enter a number: ";
        cin.clear(); // Reset the input error.
        cin.ignore(numeric_limits<streamsize>::max(), '\n'); // Skip the bad input.
    }
    return true;
}

// Finds the index on one column of one table, or nullptr if there is none.
BPlusTree* findIndex(BPlusTree* indexes[], int count, const string& tableName,
                     const string& columnName) {
    for (int i = 0; i < count; i++) {
        if (indexes[i]->getTableName() == tableName && indexes[i]->getColumnName() == columnName) {
            return indexes[i];
        }
    }
    return nullptr;
}

// Fills an index with every row of a table. An entry is the value in the
// indexed column plus the row number it is in.
void fillIndex(BPlusTree* index, const Table* table) {
    int column{table->findColumn(index->getColumnName())};
    if (column < 0) {
        return;
    }
    for (int row = 0; row < table->getRowCount(); row++) {
        index->insert(table->getValue(row, column), row);
    }
}

// Throws away the indexes on one table. An empty name means every index.
// An index stores row numbers, and rows are positions, so any insert, update,
// delete, rollback or restore can make those numbers point at the wrong row.
// In v0.13 the indexes do not follow changes yet, so dropping them is better
// than giving a wrong answer. Keeping them in sync is the job of v0.14.
void dropIndexes(BPlusTree* indexes[], int& count, const string& tableName) {
    int kept{0};
    for (int i = 0; i < count; i++) {
        if (tableName.empty() || indexes[i]->getTableName() == tableName) {
            cout << "Index " << indexes[i]->getTableName() << "." << indexes[i]->getColumnName()
                 << " was dropped because the table changed. Build it again with 15.\n";
            delete indexes[i];
        } else {
            indexes[kept] = indexes[i];
            kept++;
        }
    }
    for (int i = kept; i < count; i++) {
        indexes[i] = nullptr;
    }
    count = kept;
}

Table* findTable(Table* tables[], int count, const string& name) {
    for (int i = 0; i < count; i++) {
        if (tables[i]->getName() == name) {
            return tables[i];
        }
    }
    return nullptr;
}

// Asks for a table name and returns that table, or nullptr if it is not found.
Table* askForTable(Table* tables[], int count) {
    string name;
    cout << "Table name: ";
    cin >> name;
    Table* table{findTable(tables, count, name)};
    if (table == nullptr) {
        cout << "No table named " << name << ".\n";
    }
    return table;
}

// Asks for one value per column. 
string* askForRow(Table* table) {
    string* values{new string[table->getColumnCount()]};
    for (int i = 0; i < table->getColumnCount(); i++) {
        cout << table->getColumnName(i) << ": ";
        cin >> values[i];
    }
    return values;
}

// Stops the program right away, like pulling the plug. exit() ends the
// program without running the rest of main, so nothing gets saved and
// the log is not emptied.
void crash(const string& message) {
    cout << "\n*** CRASH! " << message << " ***\n";
    cout << "Start IronDB again to see what was left behind." << endl;
    exit(1);
}

// Frees every table in the array and sets the count back to 0.
void deleteTables(Table* tables[], int& count) {
    for (int i = 0; i < count; i++) {
        delete tables[i];
        tables[i] = nullptr;
    }
    count = 0;
}

bool fileExists(const string& fileName) {
    ifstream in(fileName);
    return in.is_open();
}

// Copies a file line by line. Returns false if something went wrong.
bool copyFile(const string& from, const string& to) {
    ifstream in(from);
    ofstream out(to);
    if (!in || !out) {
        return false;
    }
    string line;
    while (getline(in, line)) {
        out << line << "\n";
    }
    out.close();
    return !out.fail();
}

// Reads the save number from a save file. It is on the line just before the
// checksum: "CHECKPOINT <number>". Returns 0 for files from before v0.12.
int readCheckpoint(const string& fileName) {
    ifstream in(fileName);
    string line;
    string lineBefore;
    string lastLine;
    while (getline(in, line)) {
        lineBefore = lastLine;
        lastLine = line;
    }
    stringstream words(lineBefore);
    string word;
    int number{0};
    if (words >> word >> number && word == "CHECKPOINT") {
        return number;
    }
    return 0;
}

// Saves every table to DATA_FILE. The first line is the number of tables.
// After the tables comes the save number (the checkpoint), and the last line
// is the checksum of everything above it.
// Once the save works:
//   1. DATA_FILE is copied to BACKUP_FILE, so there is always a copy of the
//      last save that finished. If a later save crashes halfway, the backup
//      is still whole.
//   2. The log is emptied, because the data file now has every change in it.
// If the save fails, the log is kept.
// If crashHalfway is true, the program crashes after writing only half of
// the tables, so the data file is left half written (used by the CRASH command).
void saveTables(Table* tables[], int count, WriteAheadLog& log, bool crashHalfway = false) {
    ofstream out(DATA_FILE);
    if (!out) {
        cout << "Could not save to " << DATA_FILE << ".\n";
        return;
    }
    out << count << endl;
    for (int i = 0; i < count; i++) {
        if (crashHalfway && i == count / 2) {
            out.flush(); // Make sure the half that was written is really in the file.
            crash("IronDB stopped halfway through saving.");
        }
        tables[i]->save(out);
    }
    if (crashHalfway) {
        // Only reached when there are no tables to write.
        out.flush();
        crash("IronDB stopped halfway through saving.");
    }
    // Every save gets the next number. The log uses it to tell which
    // changes are already in this file.
    int nextCheckpoint{log.getCheckpoint() + 1};
    out << "CHECKPOINT " << nextCheckpoint << endl;
    out.close();
    if (!out) {
        cout << "Something went wrong while saving. The log was kept.\n";
        return;
    }
    // The checksum goes on last. A save that never got this far has no
    // checksum line, so it is not trusted the next time IronDB starts.
    if (!addChecksum(DATA_FILE)) {
        cout << "Could not add the checksum to " << DATA_FILE << ". The log was kept.\n";
        return;
    }
    if (!copyFile(DATA_FILE, BACKUP_FILE)) {
        cout << "Warning: could not update the backup " << BACKUP_FILE << ".\n";
    }
    log.setCheckpoint(nextCheckpoint);
    log.clear();
    cout << "Saved " << count << " table(s) to " << DATA_FILE << ".\n";
}

// A change made outside a transaction counts as its own small transaction,
// so it gets a BEGIN before it and a COMMIT after it in the log.
void startChange(WriteAheadLog& log, const Transaction& transaction) {
    if (!transaction.isActive()) {
        log.logBegin();
    }
}

void finishChange(WriteAheadLog& log, const Transaction& transaction) {
    if (!transaction.isActive()) {
        log.logCommit();
    }
}

// Reads one table from the file. Returns nullptr if the file is broken.
Table* loadTable(ifstream& in) {
    string name;
    int numColumns{0};
    int numRows{0};
    in >> name >> numColumns >> numRows;
    if (!in || numColumns < 1 || numRows < 0) {
        return nullptr;
    }

    string* columnNames{new string[numColumns]};
    for (int i = 0; i < numColumns; i++) {
        in >> columnNames[i];
    }
    Table* table{new Table(name, columnNames, numColumns)};
    delete[] columnNames;

    string* values{new string[numColumns]};
    for (int row = 0; row < numRows; row++) {
        for (int i = 0; i < numColumns; i++) {
            in >> values[i];
        }
        table->insertRow(values);
    }
    delete[] values;

    // If we ran out of file part way through, the table is incomplete.
    if (!in) {
        delete table;
        return nullptr;
    }
    return table;
}

// Loads saved tables from a file into the array and returns how many were loaded.
// If there is no file yet, nothing is loaded. damaged is set to true if the
// file is not complete (for example, a save that crashed halfway) or if its
// checksum does not match (the file was damaged or edited by hand).
int loadTables(Table* tables[], const string& fileName, bool& damaged) {
    damaged = false;
    ChecksumResult check{checkFile(fileName)};
    if (check == CHECKSUM_WRONG) {
        cout << "Warning: the checksum in " << fileName << " does not match. "
             << "It was damaged or edited by hand.\n";
        damaged = true;
        return 0;
    }
    ifstream in(fileName);
    if (!in) {
        return 0;
    }
    int count{0};
    if (!(in >> count) || count < 0) {
        damaged = true; // Every save starts with the table count, so this file is broken.
        return 0;
    }

    int loaded{0};
    while (loaded < count && loaded < MAX_TABLES) {
        Table* table{loadTable(in)};
        if (table == nullptr) {
            damaged = true;
            break;
        }
        tables[loaded] = table;
        loaded++;
    }
    in.close();

    // A file with no checksum line can still load fine, but it was not checked.
    if (!damaged && check == CHECKSUM_MISSING) {
        cout << "Note: " << fileName << " has no checksum, so it could not be checked.\n";
    }
    return loaded;
}

int main() {
    Table* tables[MAX_TABLES]{};
    // The indexes live here the same way the tables do, in a fixed array.
    BPlusTree* indexes[MAX_INDEXES]{};
    int indexCount{0};
    bool damaged{false};
    int tableCount{loadTables(tables, DATA_FILE, damaged)};
    int checkpoint{0}; // The save number of the file the tables came from.
    if (!damaged) {
        checkpoint = readCheckpoint(DATA_FILE);
    }

    // A damaged data file means a save crashed halfway. Throw away the half
    // that loaded and use the backup of the last save that finished instead.
    if (damaged) {
        cout << "Warning: " << DATA_FILE << " is damaged and will not be used.\n";
        deleteTables(tables, tableCount);
        // Recovery saves over the data file, so keep a copy of the damaged
        // one first. Nothing is thrown away, even if the backup is bad too.
        if (copyFile(DATA_FILE, DAMAGED_FILE)) {
            cout << "  The damaged file was kept in " << DAMAGED_FILE << " so you can look at it.\n";
        }
        if (fileExists(BACKUP_FILE)) {
            bool backupDamaged{false};
            tableCount = loadTables(tables, BACKUP_FILE, backupDamaged);
            if (backupDamaged) {
                cout << "The backup " << BACKUP_FILE << " is damaged too. Starting with no tables.\n";
                deleteTables(tables, tableCount);
            } else {
                cout << "Loaded " << tableCount << " table(s) from the backup " << BACKUP_FILE << ".\n";
                checkpoint = readCheckpoint(BACKUP_FILE);
            }
        } else {
            // No save ever finished, so the log has every change from the start.
            cout << "No backup found. Starting with no tables and rebuilding from the log.\n";
        }
    } else if (tableCount > 0) {
        cout << "Loaded " << tableCount << " table(s) from " << DATA_FILE << ".\n";
    }

    // Redo the committed changes that were in the log when IronDB crashed.
    WriteAheadLog log(LOG_FILE, HISTORY_FILE);
    log.setCheckpoint(checkpoint);

    // The history needs a starting point. If there is no history yet (a
    // database from before v0.11), it starts with the tables loaded now.
    if (!fileExists(HISTORY_FILE) && tableCount > 0) {
        log.writeSnapshot(tables, tableCount);
        cout << "Started the history in " << HISTORY_FILE << " with the tables there are now.\n";
    }

    int leftover{log.recover(tables, tableCount, MAX_TABLES)};
    log.open();
    if (leftover > 0) {
        cout << "  The old log was kept in " << LOG_FILE << ".old so you can look at it.\n";
    }

    // Save right away so the data file is complete and the log starts empty.
    if (damaged || leftover > 0) {
        saveTables(tables, tableCount, log);
        cout << "Recovery finished.\n";
    }

    Transaction transaction;

    // Keep showing the menu until the user picks 0.
    int choice{-1};
    while (choice != 0) {
        cout << "\n====================\n";
        cout << "    IRONDB v0.13\n";
        cout << "====================\n";
        if (transaction.isActive()) {
            cout << "[Transaction open: " << transaction.getChangeCount() << " change(s) not committed]\n";
        }
        cout << "1. Create Table\n";
        cout << "2. Insert Row\n";
        cout << "3. Show Table\n";
        cout << "4. List Tables\n";
        cout << "5. Update Row\n";
        cout << "6. Save\n";
        cout << "7. Delete Row\n";
        cout << "8. Begin Transaction\n";
        cout << "9. Commit\n";
        cout << "10. Rollback\n";
        cout << "11. Show Log\n";
        cout << "12. Crash (test)\n";
        cout << "13. Restore to Time\n";
        cout << "14. Compact History\n";
        cout << "15. Create Index\n";
        cout << "16. Find (index)\n";
        cout << "17. Show Index\n";
        cout << "18. Speed Test\n";
        cout << "0. Exit" << endl; // force buffer flush

        cout << "Enter your choice: ";
        if (!readInt(choice)) {
            break;
        }

        switch (choice) {
            case 1: {
                if (tableCount == MAX_TABLES) {
                    cout << "Table limit reached.\n";
                    break;
                }
                string name;
                cout << "Table name: ";
                cin >> name;
                if (findTable(tables, tableCount, name) != nullptr) {
                    cout << "A table named " << name << " already exists.\n";
                    break;
                }

                int numColumns{0};
                cout << "Number of columns: ";
                if (!readInt(numColumns) || numColumns < 1) {
                    cout << "A table needs at least one column.\n";
                    break;
                }

                string* columnNames{new string[numColumns]};
                for (int i = 0; i < numColumns; i++) {
                    cout << "Column " << i + 1 << " name: ";
                    cin >> columnNames[i];
                }
                // Write to the log first, then make the change.
                startChange(log, transaction);
                log.logCreate(name, columnNames, numColumns);
                tables[tableCount] = new Table(name, columnNames, numColumns);
                tableCount++;
                delete[] columnNames;
                if (transaction.isActive()) {
                    transaction.recordCreate(tables[tableCount - 1]);
                }
                finishChange(log, transaction);
                cout << "Created table " << name << ".\n";
                break;
            }

            case 2: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                string* values{askForRow(table)};
                startChange(log, transaction);
                log.logInsert(table, values);
                table->insertRow(values);
                delete[] values;
                if (transaction.isActive()) {
                    transaction.recordInsert(table);
                }
                finishChange(log, transaction);
                dropIndexes(indexes, indexCount, table->getName());
                cout << "Row added.\n";
                break;
            }

            case 3: {
                Table* table{askForTable(tables, tableCount)};
                if (table != nullptr) {
                    table->print();
                }
                break;
            }

            case 4:
                if (tableCount == 0) {
                    cout << "No tables yet.\n";
                }
                for (int i = 0; i < tableCount; i++) {
                    cout << tables[i]->getName() << " (" << tables[i]->getColumnCount()
                         << " columns, " << tables[i]->getRowCount() << " rows)\n";
                }
                break;

            case 5: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                int row{0};
                cout << "Row number: ";
                if (!readInt(row) || row < 0 || row >= table->getRowCount()) {
                    cout << "Invalid row.\n";
                    break;
                }
                string* values{askForRow(table)};
                startChange(log, transaction);
                log.logUpdate(table, row, values);
                if (transaction.isActive()) {
                    transaction.recordUpdate(table, row); // Remember the old row first.
                }
                table->updateRow(row, values);
                delete[] values;
                finishChange(log, transaction);
                dropIndexes(indexes, indexCount, table->getName());
                cout << "Row updated.\n";
                break;
            }

            case 6:
                // Saving now would write changes that might still be rolled back.
                if (transaction.isActive()) {
                    cout << "A transaction is open. Commit (9) or roll back (10) first.\n";
                    break;
                }
                saveTables(tables, tableCount, log);
                break;

            case 7: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                if (table->getRowCount() == 0) {
                    cout << "This table has no rows to delete.\n";
                    break;
                }
                int row{0};
                cout << "Row number to delete: ";
                if (!readInt(row) || row < 0 || row >= table->getRowCount()) {
                    cout << "Invalid row.\n";
                    break;
                }
                startChange(log, transaction);
                log.logDelete(table, row);
                if (transaction.isActive()) {
                    transaction.recordDelete(table, row); // Remember the row before it is gone.
                }
                table->deleteRow(row);
                finishChange(log, transaction);
                dropIndexes(indexes, indexCount, table->getName());
                cout << "Row " << row << " deleted. Rows after it moved up one spot.\n";
                break;
            }

            case 8:
                if (transaction.isActive()) {
                    cout << "A transaction is already open.\n";
                    break;
                }
                log.logBegin();
                transaction.begin();
                cout << "Transaction started. Changes can be undone until you commit.\n";
                break;

            case 9:
                if (!transaction.isActive()) {
                    cout << "No transaction is open.\n";
                    break;
                }
                cout << "Committed " << transaction.getChangeCount() << " change(s).\n";
                log.logCommit(); // Once COMMIT is in the log, the changes count.
                transaction.commit();
                saveTables(tables, tableCount, log); // A commit is written to the file right away.
                break;

            case 10:
                if (!transaction.isActive()) {
                    cout << "No transaction is open.\n";
                    break;
                }
                cout << "Rolled back " << transaction.getChangeCount() << " change(s).\n";
                log.logRollback();
                transaction.rollback(tables, tableCount);
                // A rollback can undo changes in any table, so no index is trusted.
                dropIndexes(indexes, indexCount, "");
                break;

            case 11:
                log.print();
                break;

            case 12: {
                // Used to test what IronDB leaves behind after a crash.
                cout << "1. Crash now (nothing is saved)\n";
                cout << "2. Crash in the middle of saving\n";
                cout << "Pick a crash: ";
                int crashType{0};
                if (!readInt(crashType)) {
                    break;
                }
                if (crashType == 1) {
                    crash("IronDB stopped without saving.");
                } else if (crashType == 2) {
                    // Same rule as Save: never write changes that are not committed.
                    if (transaction.isActive()) {
                        cout << "A transaction is open. Commit (9) or roll back (10) first.\n";
                        break;
                    }
                    saveTables(tables, tableCount, log, true);
                } else {
                    cout << "Invalid crash type.\n";
                }
                break;
            }

            case 13: {
                // Same rule as Save: a restore cannot happen in the middle of a transaction.
                if (transaction.isActive()) {
                    cout << "A transaction is open. Commit (9) or roll back (10) first.\n";
                    break;
                }
                // Save first, so every change made so far is in the history.
                saveTables(tables, tableCount, log);
                cout << "Restore points (how the database was right after each commit):\n";
                int points{log.listRestorePoints()};
                if (points == 0) {
                    cout << "There are no restore points yet.\n";
                    break;
                }
                cout << "Pick a restore point (0 to cancel): ";
                int point{0};
                if (!readInt(point) || point == 0) {
                    cout << "Restore cancelled.\n";
                    break;
                }
                if (point < 0 || point > points) {
                    cout << "Invalid restore point.\n";
                    break;
                }

                // Rebuild the tables from the history in a separate array.
                Table* restored[MAX_TABLES]{};
                int restoredCount{0};
                log.restoreTo(point, restored, restoredCount, MAX_TABLES);

                // Write-ahead: the whole restore goes in the log first, as one
                // transaction that deletes every table and creates the restored ones.
                log.logBegin();
                log.logReset();
                log.logTables(restored, restoredCount);
                log.logCommit();

                // Swap the restored tables in for the current ones.
                deleteTables(tables, tableCount);
                for (int i = 0; i < restoredCount; i++) {
                    tables[i] = restored[i];
                }
                tableCount = restoredCount;
                // Every table was replaced, so the old indexes point at tables
                // that no longer exist.
                dropIndexes(indexes, indexCount, "");
                cout << "Restored to point " << point << " (" << tableCount << " table(s)).\n";
                saveTables(tables, tableCount, log);
                break;
            }

            case 14: {
                if (transaction.isActive()) {
                    cout << "A transaction is open. Commit (9) or roll back (10) first.\n";
                    break;
                }
                // Save first, so every change made so far is in the history.
                saveTables(tables, tableCount, log);
                cout << "Restore points:\n";
                int points{log.listRestorePoints()};
                if (points == 0) {
                    cout << "There are no restore points yet.\n";
                    break;
                }
                cout << "Every restore point up to the one you pick is merged into one snapshot.\n";
                cout << "You can still restore to that point and every point after it.\n";
                cout << "Compact up to which point? (0 to cancel): ";
                int point{0};
                if (!readInt(point) || point == 0) {
                    cout << "Compaction cancelled.\n";
                    break;
                }
                if (point < 0 || point > points) {
                    cout << "Invalid restore point.\n";
                    break;
                }
                int entriesBefore{0};
                int entriesAfter{0};
                if (log.compactTo(point, MAX_TABLES, entriesBefore, entriesAfter)) {
                    cout << "History compacted from " << entriesBefore << " to " << entriesAfter
                         << " entries. Restore points left: " << points - point + 1 << ".\n";
                    cout << "The old history was kept in " << HISTORY_FILE << ".old.\n";
                } else {
                    cout << "Could not compact the history. Nothing was changed.\n";
                }
                break;
            }

            case 15: {
                if (indexCount == MAX_INDEXES) {
                    cout << "Index limit reached.\n";
                    break;
                }
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                string column;
                cout << "Column name: ";
                cin >> column;
                if (table->findColumn(column) < 0) {
                    cout << "No column named " << column << " in " << table->getName() << ".\n";
                    break;
                }
                if (findIndex(indexes, indexCount, table->getName(), column) != nullptr) {
                    cout << "There is already an index on " << table->getName() << "." << column << ".\n";
                    break;
                }
                indexes[indexCount] = new BPlusTree(table->getName(), column);
                fillIndex(indexes[indexCount], table);
                cout << "Built an index on " << table->getName() << "." << column << " over "
                     << indexes[indexCount]->getEntryCount() << " row(s).\n";
                if (!indexes[indexCount]->validate()) {
                    cout << "Warning: the new index did not pass validate().\n";
                }
                indexCount++;
                break;
            }

            case 16: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                string column;
                cout << "Column name: ";
                cin >> column;
                int columnNumber{table->findColumn(column)};
                if (columnNumber < 0) {
                    cout << "No column named " << column << " in " << table->getName() << ".\n";
                    break;
                }
                cout << "1. equals\n";
                cout << "2. between\n";
                cout << "Pick a search: ";
                int mode{0};
                if (!readInt(mode)) {
                    break;
                }
                if (mode != 1 && mode != 2) {
                    cout << "Invalid search.\n";
                    break;
                }
                // An equals search is just a range with the same value at both
                // ends, so the rest of the code only has to handle one case.
                string low;
                string high;
                if (mode == 1) {
                    cout << "Value: ";
                    cin >> low;
                    high = low;
                } else {
                    cout << "From: ";
                    cin >> low;
                    cout << "To: ";
                    cin >> high;
                }

                int room{table->getRowCount() + 1};
                int* found{new int[room]};
                int count{0};
                BPlusTree* index{findIndex(indexes, indexCount, table->getName(), column)};
                if (index != nullptr) {
                    if (mode == 1) {
                        count = index->findEqual(low, found, room);
                    } else {
                        count = index->findRange(low, high, found, room);
                    }
                    cout << "Used the index on " << table->getName() << "." << column
                         << ". Nodes visited: " << index->getNodesVisited() << ".\n";
                } else {
                    // No index, so every single row has to be looked at. This is
                    // the slow way the database worked before v0.13.
                    for (int row = 0; row < table->getRowCount(); row++) {
                        string value{table->getValue(row, columnNumber)};
                        if (compareKeys(value, low) >= 0 && compareKeys(value, high) <= 0) {
                            found[count] = row;
                            count++;
                        }
                    }
                    cout << "There is no index on " << table->getName() << "." << column
                         << ", so all " << table->getRowCount()
                         << " row(s) were checked. Build one with 15.\n";
                }

                if (count == 0) {
                    cout << "No matching rows.\n";
                }
                for (int i = 0; i < count; i++) {
                    cout << "row " << found[i];
                    for (int c = 0; c < table->getColumnCount(); c++) {
                        cout << " | " << table->getValue(found[i], c);
                    }
                    cout << "\n";
                }
                cout << count << " row(s) found.\n";
                delete[] found;
                break;
            }

            case 17: {
                if (indexCount == 0) {
                    cout << "There are no indexes yet. Build one with 15.\n";
                    break;
                }
                for (int i = 0; i < indexCount; i++) {
                    cout << i + 1 << ". " << indexes[i]->getTableName() << "."
                         << indexes[i]->getColumnName() << "\n";
                }
                cout << "Pick an index (0 to cancel): ";
                int pick{0};
                if (!readInt(pick) || pick == 0) {
                    break;
                }
                if (pick < 1 || pick > indexCount) {
                    cout << "Invalid index.\n";
                    break;
                }
                indexes[pick - 1]->print();
                cout << "validate(): " << (indexes[pick - 1]->validate() ? "OK" : "FAILED") << "\n";
                break;
            }

            case 18: {
                // A demo of why the index is worth having. The table it uses is
                // built in memory only: it is never put in tables, the log or
                // the history, so nothing that gets saved is touched by it.
                const int SPEED_ROWS{100000};
                const int SPEED_LOOKUPS{1000};
                cout << "Building a temporary table of " << SPEED_ROWS
                     << " rows of random numbers in memory...\n";
                string speedColumns[1]{"value"};
                Table* bigTable{new Table("speedtest", speedColumns, 1)};
                srand(12345); // A fixed seed, so every run uses the same numbers.
                string* values{new string[SPEED_ROWS]};
                string oneRow[1];
                for (int i = 0; i < SPEED_ROWS; i++) {
                    values[i] = to_string(rand() % SPEED_ROWS);
                    oneRow[0] = values[i];
                    bigTable->insertRow(oneRow);
                }
                // Both searches look for the same values, or the race would not
                // be fair.
                string* targets{new string[SPEED_LOOKUPS]};
                for (int i = 0; i < SPEED_LOOKUPS; i++) {
                    targets[i] = values[rand() % SPEED_ROWS];
                }

                cout << "Building the index...\n";
                BPlusTree* index{new BPlusTree("speedtest", "value")};
                chrono::steady_clock::time_point buildStart{chrono::steady_clock::now()};
                fillIndex(index, bigTable);
                chrono::steady_clock::time_point buildEnd{chrono::steady_clock::now()};

                cout << "Running " << SPEED_LOOKUPS << " lookups the slow way...\n";
                int scanHits{0};
                chrono::steady_clock::time_point scanStart{chrono::steady_clock::now()};
                for (int i = 0; i < SPEED_LOOKUPS; i++) {
                    for (int row = 0; row < SPEED_ROWS; row++) {
                        if (compareKeys(bigTable->getValue(row, 0), targets[i]) == 0) {
                            scanHits++;
                        }
                    }
                }
                chrono::steady_clock::time_point scanEnd{chrono::steady_clock::now()};

                cout << "Running the same " << SPEED_LOOKUPS << " lookups with the index...\n";
                int* found{new int[SPEED_ROWS]};
                int indexHits{0};
                long long visited{0};
                chrono::steady_clock::time_point treeStart{chrono::steady_clock::now()};
                for (int i = 0; i < SPEED_LOOKUPS; i++) {
                    indexHits += index->findEqual(targets[i], found, SPEED_ROWS);
                    visited += index->getNodesVisited();
                }
                chrono::steady_clock::time_point treeEnd{chrono::steady_clock::now()};

                long long buildMs{chrono::duration_cast<chrono::milliseconds>(buildEnd - buildStart).count()};
                long long scanMs{chrono::duration_cast<chrono::milliseconds>(scanEnd - scanStart).count()};
                long long treeMs{chrono::duration_cast<chrono::milliseconds>(treeEnd - treeStart).count()};
                cout << "\n";
                cout << "Rows: " << SPEED_ROWS << "   Lookups: " << SPEED_LOOKUPS << "\n";
                cout << "Building the index took " << buildMs << " ms (once).\n";
                cout << "Full scan: " << scanMs << " ms, " << scanHits << " row(s) found.\n";
                cout << "B+ tree:   " << treeMs << " ms, " << indexHits << " row(s) found.\n";
                cout << "A full scan reads all " << SPEED_ROWS << " rows every single time.\n";
                cout << "The index visited " << visited / SPEED_LOOKUPS << " node(s) per lookup on average.\n";
                // Both searches have to agree, or one of them is wrong and the
                // times mean nothing.
                if (scanHits != indexHits) {
                    cout << "Warning: the two searches did not find the same rows.\n";
                }
                if (!index->validate()) {
                    cout << "Warning: the index did not pass validate().\n";
                }

                delete[] found;
                delete[] targets;
                delete[] values;
                delete index;
                delete bigTable;
                cout << "The temporary table and its index were deleted.\n";
                break;
            }

            case 0:
                cout << "Exiting IronDB.\n";
                break;

            default:
                cout << "Invalid choice. Try again.\n";
                break;
        }
    }

    // Changes that were never committed do not count, so undo them before saving.
    if (transaction.isActive()) {
        cout << "Transaction was not committed. Rolling back "
             << transaction.getChangeCount() << " change(s).\n";
        log.logRollback();
        transaction.rollback(tables, tableCount);
    }

    // Save before quitting so nothing is lost. This also empties the log.
    saveTables(tables, tableCount, log);

    for (int i = 0; i < indexCount; i++) {
        delete indexes[i];
    }
    for (int i = 0; i < tableCount; i++) {
        delete tables[i];
    }
    return 0;
}
