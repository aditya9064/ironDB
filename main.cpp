/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas, Aditya Miriyala, Khushal Lingamaneni
Last Modified: 2026-12-07
**/

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include "Checksum.h"
#include "Table.h"
#include "Transaction.h"
#include "WriteAheadLog.h"
using namespace std;

const int MAX_TABLES{10};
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
        cout << "    IRONDB v0.12\n";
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

    for (int i = 0; i < tableCount; i++) {
        delete tables[i];
    }
    return 0;
}
