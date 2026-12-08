/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas, Khushal Lingamaneni
Last Modified: 2026-12-07
**/

#include "WriteAheadLog.h"
#include <cstdio>
#include <ctime>
#include <iostream>
#include <sstream>
using namespace std;

// Returns the kind of entry (BEGIN, INSERT, ...), the word after the number.
string entryType(const string& entry) {
    stringstream line(entry);
    int number{0};
    string type;
    line >> number >> type;
    return type;
}

// Returns the number in a "CHECKPOINT <number>" entry.
int checkpointNumber(const string& entry) {
    stringstream line(entry);
    int number{0};
    string type;
    int checkpoint{-1};
    line >> number >> type >> checkpoint;
    return checkpoint;
}

// Returns the entry without the number at the front, for printing.
string entryText(const string& entry) {
    int space{static_cast<int>(entry.find(' '))};
    if (space == -1) {
        return entry;
    }
    return entry.substr(space + 1);
}

// Returns the time saved in a COMMIT entry as a date and time, like
// 2026-12-07 20:15:02. Logs from before v0.11 have no time in their COMMITs.
string commitTime(const string& entry) {
    stringstream line(entry);
    int number{0};
    string type;
    time_t seconds{0};
    line >> number >> type >> seconds;
    if (!line || seconds == 0) {
        return "(time unknown)     ";
    }
    char buffer[30];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&seconds));
    return buffer;
}

// Reads every non-empty line of a file into a new array. The file is read
// twice: once to count the lines, and once to fill the array.
// Returns nullptr if there are no lines. The caller must delete[] the array.
string* readEntries(const string& fileName, int& numEntries) {
    numEntries = 0;
    string line;
    ifstream in(fileName);
    while (getline(in, line)) {
        if (!line.empty()) {
            numEntries++;
        }
    }
    in.close();
    if (numEntries == 0) {
        return nullptr;
    }

    string* entries{new string[numEntries]};
    int index{0};
    in.open(fileName);
    while (index < numEntries && getline(in, line)) {
        if (!line.empty()) {
            entries[index] = line;
            index++;
        }
    }
    in.close();
    return entries;
}

Table* findTableByName(Table* tables[], int tableCount, const string& name) {
    for (int i = 0; i < tableCount; i++) {
        if (tables[i]->getName() == name) {
            return tables[i];
        }
    }
    return nullptr;
}

// Reads one value per column from the rest of the entry.
// Returns nullptr if the entry is missing values.
string* readValues(stringstream& line, int numColumns) {
    string* values{new string[numColumns]};
    for (int i = 0; i < numColumns; i++) {
        line >> values[i];
    }
    if (!line) {
        delete[] values;
        return nullptr;
    }
    return values;
}

WriteAheadLog::WriteAheadLog(const string& logFileName, const string& historyFileName) {
    fileName = logFileName;
    historyName = historyFileName;
}

WriteAheadLog::~WriteAheadLog() {
    if (out.is_open()) {
        out.close();
    }
}

void WriteAheadLog::setCheckpoint(int number) {
    checkpoint = number;
}

int WriteAheadLog::getCheckpoint() const {
    return checkpoint;
}

int WriteAheadLog::recover(Table* tables[], int& tableCount, int maxTables) {
    int numEntries{0};
    string* entries{readEntries(fileName, numEntries)};

    // The CHECKPOINT line is not a change, so it is not counted.
    int changeEntries{0};
    int logCheckpoint{-1}; // Stays -1 for a log from before v0.12, which has no CHECKPOINT line.
    for (int i = 0; i < numEntries; i++) {
        if (entryType(entries[i]) == "CHECKPOINT") {
            logCheckpoint = checkpointNumber(entries[i]);
        } else {
            changeEntries++;
        }
    }
    if (changeEntries == 0) {
        delete[] entries;
        return 0; // Last run exited cleanly. Nothing to recover.
    }

    cout << "Recovering: IronDB did not exit cleanly. The log has " << changeEntries << " entries.\n";

    // If the crash happened after a save finished but before the log was
    // emptied, the data file already has these changes. Redoing them would
    // make them happen twice.
    if (logCheckpoint != -1 && logCheckpoint < checkpoint) {
        cout << "  The log starts after save " << logCheckpoint << ", but the data file is from save "
             << checkpoint << ".\n";
        cout << "  These changes were already saved, so nothing needs to be redone.\n";
        delete[] entries;
        return changeEntries;
    }

    ReplayResult result{replay(entries, numEntries, 0, tables, tableCount, maxTables)};
    delete[] entries;

    cout << "  Redid " << result.redone << " committed transaction(s) (" << result.changes << " change(s)).\n";
    cout << "  Threw away " << result.thrownAway << " unfinished transaction(s).\n";
    if (result.rolledBack > 0) {
        cout << "  Skipped " << result.rolledBack << " rolled back transaction(s).\n";
    }
    return changeEntries;
}

// Walks the entries from top to bottom. A transaction's changes are only made
// when its COMMIT is reached. If lastCommit is more than 0, it stops right
// after that many commits (used to restore to a point in time).
ReplayResult WriteAheadLog::replay(const string* entries, int numEntries, int lastCommit,
                                   Table* tables[], int& tableCount, int maxTables) {
    ReplayResult result;
    int start{-1}; // Where the open transaction's BEGIN is, or -1 if none is open.
    for (int i = 0; i < numEntries; i++) {
        string type{entryType(entries[i])};
        if (type == "BEGIN") {
            if (start != -1) {
                result.thrownAway++; // The one before never finished.
            }
            start = i;
        } else if (type == "COMMIT" && start != -1) {
            // This transaction finished, so redo every change in it.
            for (int j = start + 1; j < i; j++) {
                if (redo(entries[j], tables, tableCount, maxTables)) {
                    result.changes++;
                } else {
                    cout << "  Skipped an entry that did not make sense: " << entries[j] << "\n";
                }
            }
            result.redone++;
            start = -1;
            if (result.redone == lastCommit) {
                result.stopIndex = i;
                return result;
            }
        } else if (type == "ROLLBACK" && start != -1) {
            result.rolledBack++; // It was undone on purpose, so there is nothing to redo.
            start = -1;
        }
    }
    if (start != -1) {
        result.thrownAway++; // The last transaction never reached COMMIT.
    }
    return result;
}

// Makes one logged change to the tables, the same way the menu would.
// Returns false if the entry does not make sense (for example, a half-written line).
bool WriteAheadLog::redo(const string& entry, Table* tables[], int& tableCount, int maxTables) {
    stringstream line(entry);
    int number{0};
    string type;
    line >> number >> type;
    if (!line) {
        return false;
    }

    // RESET deletes every table. A restore logs it before the restored tables.
    // SNAPSHOT does the same thing, but marks a snapshot made by compaction.
    if (type == "RESET" || type == "SNAPSHOT") {
        for (int i = 0; i < tableCount; i++) {
            delete tables[i];
            tables[i] = nullptr;
        }
        tableCount = 0;
        return true;
    }

    string tableName;
    line >> tableName;
    if (!line) {
        return false;
    }

    if (type == "CREATE") {
        int numColumns{0};
        line >> numColumns;
        if (!line || numColumns < 1 || tableCount == maxTables
            || findTableByName(tables, tableCount, tableName) != nullptr) {
            return false;
        }
        string* columnNames{readValues(line, numColumns)};
        if (columnNames == nullptr) {
            return false;
        }
        tables[tableCount] = new Table(tableName, columnNames, numColumns);
        tableCount++;
        delete[] columnNames;
        return true;
    }

    Table* table{findTableByName(tables, tableCount, tableName)};
    if (table == nullptr) {
        return false;
    }

    if (type == "INSERT") {
        string* values{readValues(line, table->getColumnCount())};
        if (values == nullptr) {
            return false;
        }
        table->insertRow(values);
        delete[] values;
        return true;
    }

    // UPDATE and DELETE both start with a row number.
    int row{-1};
    line >> row;
    if (!line || row < 0 || row >= table->getRowCount()) {
        return false;
    }
    if (type == "UPDATE") {
        string* values{readValues(line, table->getColumnCount())};
        if (values == nullptr) {
            return false;
        }
        table->updateRow(row, values);
        delete[] values;
        return true;
    }
    if (type == "DELETE") {
        table->deleteRow(row);
        return true;
    }
    return false;
}

// If the log still has entries, IronDB did not exit cleanly last time.
// Those entries go into the history, and are moved to a ".old" file so
// they are not erased.
int WriteAheadLog::open() {
    int leftover{0};
    ifstream in(fileName);
    string line;
    while (getline(in, line)) {
        if (!line.empty() && entryType(line) != "CHECKPOINT") {
            leftover++;
        }
    }
    in.close();

    if (leftover > 0) {
        if (!archive()) {
            cout << "Warning: could not add the old log to " << historyName << ".\n";
        }
        string oldName{fileName + ".old"};
        remove(oldName.c_str());
        rename(fileName.c_str(), oldName.c_str());
    }

    // The log has no changes in it now, so it can be started over with the
    // current checkpoint as its first line.
    out.open(fileName);
    if (!out) {
        cout << "Warning: could not open " << fileName << ". Changes will not be logged.\n";
    }
    entryCount = 0;
    writeCheckpoint();
    return leftover;
}

void WriteAheadLog::logBegin() {
    writeEntry("BEGIN");
}

// time(nullptr) gives the time right now, in seconds since 1970.
void WriteAheadLog::logCommit() {
    writeEntry("COMMIT " + to_string(time(nullptr)));
}

void WriteAheadLog::logRollback() {
    writeEntry("ROLLBACK");
}

// CREATE <table> <number of columns> <column names...>
void WriteAheadLog::logCreate(const string& tableName, const string* columnNames, int numColumns) {
    string text{"CREATE " + tableName + " " + to_string(numColumns)};
    for (int i = 0; i < numColumns; i++) {
        text += " " + columnNames[i];
    }
    writeEntry(text);
}

// INSERT <table> <values...>
void WriteAheadLog::logInsert(const Table* table, const string* values) {
    string text{"INSERT " + table->getName()};
    for (int i = 0; i < table->getColumnCount(); i++) {
        text += " " + values[i];
    }
    writeEntry(text);
}

// UPDATE <table> <row> <new values...>
void WriteAheadLog::logUpdate(const Table* table, int row, const string* values) {
    string text{"UPDATE " + table->getName() + " " + to_string(row)};
    for (int i = 0; i < table->getColumnCount(); i++) {
        text += " " + values[i];
    }
    writeEntry(text);
}

// DELETE <table> <row>
void WriteAheadLog::logDelete(const Table* table, int row) {
    writeEntry("DELETE " + table->getName() + " " + to_string(row));
}

// RESET (deletes every table)
void WriteAheadLog::logReset() {
    writeEntry("RESET");
}

// SNAPSHOT (deletes every table, then the snapshot's tables are created)
void WriteAheadLog::logSnapshot() {
    writeEntry("SNAPSHOT");
}

void WriteAheadLog::logTables(Table* tables[], int tableCount) {
    for (int t = 0; t < tableCount; t++) {
        Table* table{tables[t]};
        string* columnNames{new string[table->getColumnCount()]};
        for (int i = 0; i < table->getColumnCount(); i++) {
            columnNames[i] = table->getColumnName(i);
        }
        logCreate(table->getName(), columnNames, table->getColumnCount());
        delete[] columnNames;

        for (int row = 0; row < table->getRowCount(); row++) {
            string* values{table->copyRow(row)};
            logInsert(table, values);
            delete[] values;
        }
    }
}

// The log file is not open yet, so out can be pointed at the history file
// for a moment. Then the normal log functions write the tables there as one
// committed transaction.
void WriteAheadLog::writeSnapshot(Table* tables[], int tableCount) {
    out.open(historyName, ios::app);
    if (!out) {
        cout << "Warning: could not start the history in " << historyName << ".\n";
        return;
    }
    logBegin();
    logSnapshot();
    logTables(tables, tableCount);
    logCommit();
    out.close();
    entryCount = 0;
}

int WriteAheadLog::listRestorePoints() const {
    int numEntries{0};
    string* entries{readEntries(historyName, numEntries)};
    int points{0};
    int start{-1};
    // A restore point is a COMMIT that ends a transaction, counted the same
    // way replay() counts them.
    for (int i = 0; i < numEntries; i++) {
        string type{entryType(entries[i])};
        if (type == "BEGIN") {
            start = i;
        } else if (type == "COMMIT" && start != -1) {
            points++;
            int changes{i - start - 1};
            cout << points << ". " << commitTime(entries[i]) << "  ";
            if (changes == 0) {
                cout << "(no changes)\n";
            } else if (entryType(entries[start + 1]) == "RESET") {
                cout << "(restored to an earlier point)\n";
            } else if (entryType(entries[start + 1]) == "SNAPSHOT") {
                cout << "(snapshot of everything up to here)\n";
            } else {
                cout << entryText(entries[start + 1]);
                if (changes > 1) {
                    cout << " (+" << changes - 1 << " more)";
                }
                cout << "\n";
            }
            start = -1;
        } else if (type == "ROLLBACK") {
            start = -1;
        }
    }
    delete[] entries;
    return points;
}

void WriteAheadLog::restoreTo(int point, Table* tables[], int& tableCount, int maxTables) {
    int numEntries{0};
    string* entries{readEntries(historyName, numEntries)};
    if (entries == nullptr) {
        return;
    }
    replay(entries, numEntries, point, tables, tableCount, maxTables);
    delete[] entries;
}

// Replays the history up to the restore point, then writes a new history:
// one snapshot transaction with the tables at that point, followed by every
// entry that came after it. The old history is kept in a ".old" file first,
// so a crash in the middle cannot lose it.
bool WriteAheadLog::compactTo(int point, int maxTables, int& entriesBefore, int& entriesAfter) {
    entriesBefore = 0;
    entriesAfter = 0;
    string* entries{readEntries(historyName, entriesBefore)};
    if (entries == nullptr) {
        return false;
    }
    Table** tables{new Table*[maxTables]{}};
    int tableCount{0};
    ReplayResult result{replay(entries, entriesBefore, point, tables, tableCount, maxTables)};

    bool worked{false};
    string oldName{historyName + ".old"};
    remove(oldName.c_str());
    if (result.stopIndex != -1 && rename(historyName.c_str(), oldName.c_str()) == 0) {
        // Point out at the history for a moment so the normal log functions
        // can write the snapshot. The log's own count is put back afterwards.
        int logCount{entryCount};
        out.close();
        out.open(historyName);
        entryCount = 0;
        logBegin();
        logSnapshot();
        logTables(tables, tableCount);
        writeEntry(entryText(entries[result.stopIndex])); // The same COMMIT, with its time.
        for (int i = result.stopIndex + 1; i < entriesBefore; i++) {
            entryCount++;
            out << entries[i] << endl;
        }
        entriesAfter = entryCount;
        worked = !out.fail();
        out.close();
        out.open(fileName, ios::app);
        entryCount = logCount;
    }

    for (int i = 0; i < tableCount; i++) {
        delete tables[i];
    }
    delete[] tables;
    delete[] entries;
    return worked;
}

// Adds every entry in the log to the end of the history file.
bool WriteAheadLog::archive() {
    ifstream in(fileName);
    ofstream history(historyName, ios::app);
    if (!history) {
        return false;
    }
    string line;
    while (getline(in, line)) {
        // CHECKPOINT lines only matter to the log, so they are left out.
        if (!line.empty() && entryType(line) != "CHECKPOINT") {
            history << line << "\n";
        }
    }
    history.close();
    return !history.fail();
}

// Opening a file without ios::app throws away everything in it, so the log
// is added to the history first.
void WriteAheadLog::clear() {
    out.close();
    if (!archive()) {
        cout << "Warning: could not add the log to " << historyName << ".\n";
    }
    out.open(fileName);
    entryCount = 0;
    writeCheckpoint();
}

// The first line of the log says which save it starts after. It is numbered
// 0 so it is not counted as a change.
void WriteAheadLog::writeCheckpoint() {
    if (out) {
        out << "0 CHECKPOINT " << checkpoint << endl;
    }
}

int WriteAheadLog::getEntryCount() const {
    return entryCount;
}

// Shows the log file so you can see what has happened since the last save.
void WriteAheadLog::print() const {
    if (entryCount == 0) {
        cout << "The log is empty. Everything is already saved in the data file.\n";
        return;
    }
    cout << "--- " << fileName << " (" << entryCount << " entries since last save) ---\n";
    ifstream in(fileName);
    string line;
    while (getline(in, line)) {
        cout << line << "\n";
    }
    in.close();
}

// Each entry gets a number. endl flushes the line to the file right away,
// so the entry is on disk BEFORE the change is made to the tables.
void WriteAheadLog::writeEntry(const string& text) {
    if (!out) {
        return;
    }
    entryCount++;
    out << entryCount << " " << text << endl;
}
