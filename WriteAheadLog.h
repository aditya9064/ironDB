/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas
Last Modified: 2026-12-07
**/

#ifndef WRITEAHEADLOG_H
#define WRITEAHEADLOG_H

#include <fstream>
#include <string>
#include "Table.h"

// Writes every change to a log file BEFORE the change is made to the tables.
// If IronDB crashes, the log still says what was happening, so the data can
// be rebuilt later. Each line of the log is one entry, for example:
//   3 INSERT Students Kush CS
class WriteAheadLog {
public:
    WriteAheadLog(const std::string& logFileName);
    ~WriteAheadLog();
    WriteAheadLog(const WriteAheadLog&) = delete;
    WriteAheadLog& operator=(const WriteAheadLog&) = delete;

    // Crash recovery. Reads entries left over from a crash and redoes every
    // transaction that reached COMMIT. Unfinished ones are thrown away.
    // Call this before open(). Returns how many entries were found.
    int recover(Table* tables[], int& tableCount, int maxTables);

    // Opens the log. Returns how many entries were left over from last time.
    int open();

    void logBegin();
    void logCommit();
    void logRollback();
    void logCreate(const std::string& tableName, const std::string* columnNames, int numColumns);
    void logInsert(const Table* table, const std::string* values);
    void logUpdate(const Table* table, int row, const std::string* values);
    void logDelete(const Table* table, int row);

    // Empties the log. Call this after the tables are saved to the data file.
    void clear();
    int getEntryCount() const;
    void print() const;

private:
    std::string fileName;
    std::ofstream out;
    int entryCount{0};
    void writeEntry(const std::string& text);
    bool redo(const std::string& entry, Table* tables[], int& tableCount, int maxTables);
};

#endif
