/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas
Last Modified: 2026-12-06
**/

#include "WriteAheadLog.h"
#include <cstdio>
#include <iostream>
using namespace std;

WriteAheadLog::WriteAheadLog(const string& logFileName) {
    fileName = logFileName;
}

WriteAheadLog::~WriteAheadLog() {
    if (out.is_open()) {
        out.close();
    }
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
