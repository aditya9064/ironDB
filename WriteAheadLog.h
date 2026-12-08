/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas, Khushal Lingamaneni
Last Modified: 2026-12-07
**/

#ifndef WRITEAHEADLOG_H
#define WRITEAHEADLOG_H

#include <fstream>
#include <string>
#include "Table.h"

// Counts of what happened when the log was replayed.
struct ReplayResult {
    int redone{0};     // Transactions that reached COMMIT and were redone.
    int changes{0};    // Changes made inside those transactions.
    int thrownAway{0}; // Transactions that never finished.
    int rolledBack{0}; // Transactions that were rolled back on purpose.
};

// Writes every change to a log file BEFORE the change is made to the tables.
// If IronDB crashes, the log still says what was happening, so the data can
// be rebuilt later. Each line of the log is one entry, for example:
//   3 INSERT Students Kush CS
// A COMMIT entry also has the time it happened (seconds since 1970):
//   4 COMMIT 1796688000
// Before the log is emptied, its entries are added to the end of a history
// file, which is never emptied. Replaying the history up to one COMMIT gives
// back the tables exactly as they were at that time.
class WriteAheadLog {
public:
    WriteAheadLog(const std::string& logFileName, const std::string& historyFileName);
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
    void logReset();
    // Logs a CREATE for every table and an INSERT for every row.
    void logTables(Table* tables[], int tableCount);

    // Point-in-time restore.
    // Starts the history with the tables there are now. Call this before
    // open(), only when there is no history file yet.
    void writeSnapshot(Table* tables[], int tableCount);
    // Prints every restore point (one per COMMIT in the history) and
    // returns how many there are.
    int listRestorePoints() const;
    // Builds the tables as they were right after restore point number point.
    void restoreTo(int point, Table* tables[], int& tableCount, int maxTables);

    // Adds the log to the history, then empties it. Call this after the
    // tables are saved to the data file.
    void clear();
    int getEntryCount() const;
    void print() const;

private:
    std::string fileName;
    std::string historyName;
    std::ofstream out;
    int entryCount{0};
    void writeEntry(const std::string& text);
    bool archive();
    bool redo(const std::string& entry, Table* tables[], int& tableCount, int maxTables);
    ReplayResult replay(const std::string* entries, int numEntries, int lastCommit,
                        Table* tables[], int& tableCount, int maxTables);
};

#endif
