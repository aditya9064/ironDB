/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas
Last Modified: 2026-12-07
**/

#include "WriteAheadLog.h"
#include <cstdio>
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

WriteAheadLog::WriteAheadLog(const string& logFileName) {
    fileName = logFileName;
}

WriteAheadLog::~WriteAheadLog() {
    if (out.is_open()) {
        out.close();
    }
}

// The log is read twice: once to count the entries, and once to put them in
// an array. Then the array is walked from top to bottom. A transaction's
// changes are only made when its COMMIT is reached.
int WriteAheadLog::recover(Table* tables[], int& tableCount, int maxTables) {
    int numEntries{0};
    string line;
    ifstream in(fileName);
    while (getline(in, line)) {
        if (!line.empty()) {
            numEntries++;
        }
    }
    in.close();
    if (numEntries == 0) {
        return 0; // Last run exited cleanly. Nothing to recover.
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

    cout << "Recovering: IronDB did not exit cleanly. The log has " << numEntries << " entries.\n";
    int start{-1}; // Where the open transaction's BEGIN is, or -1 if none is open.
    int redone{0};
    int changes{0};
    int thrownAway{0};
    int rolledBack{0};
    for (int i = 0; i < numEntries; i++) {
        string type{entryType(entries[i])};
        if (type == "BEGIN") {
            if (start != -1) {
                thrownAway++; // The one before never finished.
            }
            start = i;
        } else if (type == "COMMIT" && start != -1) {
            // This transaction finished, so redo every change in it.
            for (int j = start + 1; j < i; j++) {
                if (redo(entries[j], tables, tableCount, maxTables)) {
                    changes++;
                } else {
                    cout << "  Skipped an entry that did not make sense: " << entries[j] << "\n";
                }
            }
            redone++;
            start = -1;
        } else if (type == "ROLLBACK" && start != -1) {
            rolledBack++; // It was undone on purpose, so there is nothing to redo.
            start = -1;
        }
    }
    if (start != -1) {
        thrownAway++; // The last transaction never reached COMMIT.
    }
    delete[] entries;

    cout << "  Redid " << redone << " committed transaction(s) (" << changes << " change(s)).\n";
    cout << "  Threw away " << thrownAway << " unfinished transaction(s).\n";
    if (rolledBack > 0) {
        cout << "  Skipped " << rolledBack << " rolled back transaction(s).\n";
    }
    return numEntries;
}

// Makes one logged change to the tables, the same way the menu would.
// Returns false if the entry does not make sense (for example, a half-written line).
bool WriteAheadLog::redo(const string& entry, Table* tables[], int& tableCount, int maxTables) {
    stringstream line(entry);
    int number{0};
    string type;
    string tableName;
    line >> number >> type >> tableName;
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
// Those entries are moved to a ".old" file so they are not erased.
int WriteAheadLog::open() {
    int leftover{0};
    ifstream in(fileName);
    string line;
    while (getline(in, line)) {
        if (!line.empty()) {
            leftover++;
        }
    }
    in.close();

    if (leftover > 0) {
        string oldName{fileName + ".old"};
        remove(oldName.c_str());
        rename(fileName.c_str(), oldName.c_str());
    }

    // ios::app adds new entries to the end of the file.
    out.open(fileName, ios::app);
    if (!out) {
        cout << "Warning: could not open " << fileName << ". Changes will not be logged.\n";
    }
    entryCount = 0;
    return leftover;
}

void WriteAheadLog::logBegin() {
    writeEntry("BEGIN");
}

void WriteAheadLog::logCommit() {
    writeEntry("COMMIT");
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

// Opening a file without ios::app throws away everything in it.
void WriteAheadLog::clear() {
    out.close();
    out.open(fileName);
    entryCount = 0;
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
