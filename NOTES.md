# Notes

## v0.13

- Added B+ tree indexes. New BPlusNode and BPlusTree classes in BPlusTree.h / BPlusTree.cpp, and menu options 15 (Create Index), 16 (Find), 17 (Show Index) and 18 (Speed Test).
- A leaf holds the real entries: a value and the row number it is in. An internal node holds only signposts that say which child to go down. Every leaf is at the same depth, and the leaves are linked left to right with a next pointer so a range search never has to go back up to a parent.
- Each node keeps its keys in a plain array with MAX_KEYS + 1 slots. The spare slot is the trick that makes splitting simple: insert first and let the node hold one key too many for a moment, then split it.
- insertInto walks down recursively and splits on the way back up. A leaf split COPIES the first key of the new right leaf up to the parent, because the leaf still holds the real entry. An internal split MOVES its middle key up instead, because an internal key is only a signpost and the parent becomes the signpost for both halves. When the root splits, a new root is made with the two halves as its children, which is the only way the tree gets taller, and that is why every leaf stays at the same depth whatever order the values arrive in.
- MAX_KEYS is one const int set to 4, on purpose. A small node fills up after four entries, so splits happen constantly and all of the split code gets tested even on a tiny table.
- Duplicates: a column like gpa has the same value in many rows, so the value on its own is not unique. The tree is ordered by (value, row number), so every entry differs from every other one. findEqual walks down with row -1, which is lower than any real row number, so it lands on the leftmost leaf the value could be in and then follows the leaf chain to collect the rest.
- Problem found while writing compareKeys: comparing two numbers as numbers and anything else as text, as it stood, was not a consistent order. "9" is less than "10" as numbers, "10" is less than "1a" as text, and "1a" is less than "9" as text, which is a loop, and a loop would scramble the order in a column that mixes the two. Fixed by putting every number before every non-number, so the order never contradicts itself. A number key next to a word key is then just a normal comparison and does not crash.
- isNumber checks the characters by hand (an optional sign, digits and at most one dot) instead of using stod, because stod happily accepts "12abc" and would call it a number.
- validate() checks every rule: no node over MAX_KEYS keys, every node except the root at least MAX_KEYS / 2 keys, keys sorted inside each node, every signpost really dividing its two children, every leaf at the same depth, and the leaf chain giving every entry exactly once in sorted order. It prints what is wrong instead of just returning false, so a failed check says which rule broke. The easiest rule to get wrong is the count of children: a node with n keys has n + 1 children, so the children run one past the keys in every loop that copies them.
- print() does a level at a time with two arrays of node pointers, the one being printed and the one being filled with its children, then swaps them. countNodes sizes the arrays.
- Added Table::getValue(row, column) and Table::findColumn(name). An index only needs one value out of one column, and copyRow copied the whole row.
- Indexes live in BPlusTree* indexes[MAX_INDEXES] in main.cpp, the same way the tables do. The tree only stores the table and column by NAME, never a Table*, because 13. Restore to Time deletes every table and a saved pointer would be left dangling.
- Option 16 turns an equals search into a range with the same value at both ends, so there is only one case to handle after that.
- The speed test (18) builds its table in memory only. It is never put in tables, the log or the history, so nothing that gets saved is touched. Both searches look for the same 1,000 values and have to find the same number of rows, and the index has to pass validate() at the end, or the times would not mean anything.
- Tested: inserted 1 to 50 in order, 50 down to 1, and in random order with MAX_KEYS = 4, running validate() after every single insert and checking every search against a plain scan over the rows. Also 20 rows with the same gpa inserted in shuffled order (all 20 come back from one equals search, in row order), a column mixing numbers and words, ranges picked at random, a range with no matches, a range covering everything, an index built on a column that does not exist (refused), building the same index twice (refused), searching with no index (falls back to a full scan and says so), delete a row (the index is dropped with a message), a rollback and a Restore to Time (every index is dropped), and a v0.12 database with a leftover log, which recovered exactly like before and then took an index fine.
- Speed test result: 100,000 rows, 1,000 lookups. Full scan 48186 ms, B+ tree 26 ms, both finding the same 4037 rows, about 10 nodes visited per lookup instead of 100,000 rows read. Building the index took 901 ms, once. That was built without optimisation turned on, so the real numbers would be smaller, but the gap is the point. The scan side takes about 48 seconds to finish, so the test is not quick.
- One thing to know about the speed test: rand() on this compiler only goes up to 32767, so "rand() % 100000" never gives a number above that. The 100,000 rows hold about 32,000 different values, which is why 1,000 lookups found 4,037 rows and not about 1,000. It does not change what the test shows, but the numbers are not what they look like at first.
- Known limitations: the indexes do not follow changes to a table yet. An insert, update, delete, rollback or restore moves row numbers, so the index on that table is dropped with a message and has to be built again with 15. The indexes are also only in memory, so they are gone on restart. v0.14 fixes both: delete with borrow and merge, keeping the indexes in sync with every change, and saving them to irondb.idx with a checksum so they survive a crash.

## v0.12

- Added checkpoints. Every save gets the next number, and saveTables writes "CHECKPOINT <number>" after the tables, just before the checksum line (so the checksum covers it too). readCheckpoint in main.cpp reads it back from the second to last line. Files from before v0.12 count as checkpoint 0.
- The log now starts with "0 CHECKPOINT <number>", the save it starts after. It is numbered 0 and written straight to the file (writeCheckpoint), so it does not count as a change. open() and clear() start the log over with this line.
- This fixes the v0.9 known limitation. If IronDB crashed after a save finished but before the log was emptied, recovery redid those changes a second time (an inserted row showed up twice). Now recover() compares the numbers: if the log's checkpoint is older than the data file's, the changes are already saved, so nothing is redone. A log with no CHECKPOINT line (from before v0.12) is replayed like before.
- The checkpoint is only moved forward (setCheckpoint) after the save, checksum and backup all worked. When the backup is loaded, the checkpoint comes from the backup.
- CHECKPOINT lines are left out when the log is added to the history, because they only matter to the log.
- Added compaction: menu option 14. Compact History. You pick a restore point, and compactTo replays the history up to it (replay now also returns stopIndex, where it stopped). Then it writes a new history: one transaction with SNAPSHOT, a CREATE and INSERTs for the tables at that point, and the same COMMIT line (so the time stays the same), followed by every entry after that point.
- SNAPSHOT is a new entry. redo treats it like RESET (delete every table), and the restore list shows "(snapshot of everything up to here)". writeSnapshot (the starting history for an old database) now uses it too.
- The old history is renamed to irondb.history.old before the new one is written, the same way the log is kept in irondb.wal.old, so a crash in the middle cannot lose it.
- compactTo needs its own array of tables, but the size comes in as a parameter, so it uses new Table*[maxTables]{} and deletes it at the end.
- Tested: checkpoint written and log started from it, clean restart, crash after a save but before the log was emptied (row not doubled), crash now, crash halfway through saving, compacting 7 points down to 5, restoring to the snapshot point, restoring to a point after it, cancel and invalid point, and an old v0.11 database with a leftover log that has no CHECKPOINT line.
- Known limitation: if IronDB crashes inside clear(), after the log was added to the history but before the log was emptied, the history gets those entries twice. The data file is still right. The time between those two steps is very short.

## v0.11

- Added point-in-time restore: menu option 13. Restore to Time.
- The idea is "log archiving": before the log is emptied (WriteAheadLog::clear), every entry is added to the end of irondb.history. The history is never emptied, so it has every committed change since the start. Leftover entries from a crash are added to it too (in open()), before they are moved to irondb.wal.old.
- COMMIT entries now save the time: "COMMIT 1796688000". time(nullptr) from <ctime> gives the seconds since 1970. To show it, localtime and strftime turn it into "2026-12-07 20:15:02". Old COMMITs with no time show "(time unknown)".
- A restore point is a COMMIT that ends a transaction. listRestorePoints prints them all with the time and the first change. Rolled back and unfinished transactions are not restore points.
- To restore, the history is replayed from the start into a new, empty array of tables, and it stops right after the commit you picked. This uses the same code as crash recovery, so I moved the loop out of recover() into replay(), which takes how many commits to stop after (0 means all of them). The counts it returns are in a small struct, ReplayResult.
- readEntries reads a file into a string array (count first, then fill). recover, listRestorePoints and restoreTo all use it.
- The restore itself is written to the log first, like every other change: BEGIN, RESET, a CREATE and INSERTs for the restored tables, COMMIT. RESET is a new entry that deletes every table. Because the restore is a normal transaction, a crash in the middle is recovered like any other, and the history stays correct. You can even undo a restore by picking the point before it.
- A database from before v0.11 has no history, so its data would be missing from the start of the history. On startup, if there is no irondb.history and there are tables, writeSnapshot writes them into the history as the first transaction. It points the log's ofstream at the history file for a moment, because the log file is not open yet, so the normal log functions can be used.
- Tested: no restore points yet, starting the history for an old database, a rolled back transaction left out of the list, restoring to an earlier point, restart after a restore, undoing a restore, cancel and invalid point, a crash with a committed change (it shows up as a restore point), a crash right after a restore was logged, and a crash halfway through saving.
- Known limitations: the history grows forever, and every restore replays it from the very start. Checkpoints (next) can fix both. Restore points are picked from a list instead of typing a time.

## v0.10

- Added checksums. New Checksum.h / Checksum.cpp with three functions: checksumOf, addChecksum and checkFile.
- checksumOf adds up the code of every character, and each code is multiplied by its position (1, 2, 3, ...). Without the position, swapping two characters (like "SE" to "ES") gives the same sum and would not be caught. The sum is kept small with % 1000000007 so it fits in a long long.
- After saveTables finishes writing, addChecksum reads the file back and adds "CHECKSUM <number>" as the last line (opened with ios::app). The backup is copied after that, so it has a checksum too.
- checkFile reads the file line by line. Every line except the last one is part of the text, and the last line is split with stringstream into the word CHECKSUM and the number. It returns an enum: CHECKSUM_OK, CHECKSUM_MISSING or CHECKSUM_WRONG (first time using an enum).
- loadTables checks the checksum first. If it is wrong, the file counts as damaged, so the v0.9 recovery takes over: load the backup, then replay the log.
- A file with no checksum (for example, one saved by v0.9) still loads, with a note that it could not be checked. A half-written file has no checksum either, but the loader already finds those because they end early.
- Problem found while testing: if the data file and the backup are both bad, IronDB starts empty and saves right away, which erased the damaged file for good. Fixed by copying the damaged file to irondb.db.damaged before recovery.
- Tested: checksum is written, clean restart, one value edited by hand (backup loaded), two characters swapped (caught), data file and backup both edited (starts empty, damaged file kept), an old v0.9 file with no checksum, crash now, and crash halfway through saving.
- Known limitation: deleting the CHECKSUM line by hand makes the file look like an old one, so it loads without being checked.
- Terminal build: "clang++ -std=c++20 main.cpp Table.cpp Column.cpp Transaction.cpp WriteAheadLog.cpp Checksum.cpp -o build/IronDB"

## v0.9

- Added automatic crash recovery: WriteAheadLog::recover() runs when IronDB starts, before the log is opened.
- recover() reads the log twice: once to count the entries, once to put them in a string array. Then it walks the array from top to bottom.
- A transaction's changes are only redone when its COMMIT is reached. A BEGIN with no COMMIT after it never finished, so it is thrown away. A ROLLBACK means it was undone on purpose, so it is skipped.
- WriteAheadLog::redo() makes one logged change, the same way the menu does. It splits the line into words with stringstream (from <sstream>). If a line does not make sense (for example, a half-written last line), it is skipped with a message instead of crashing.
- Backup: after every save that finishes, irondb.db is copied to irondb.db.bak (copyFile, line by line). So the backup is always the last complete save, and the log has every change made since then.
- loadTables now takes a file name and sets a damaged flag. A file that is empty or ends early is damaged.
- On startup, if irondb.db is damaged, the half that loaded is deleted and the backup is loaded instead. If there is no backup (the very first save crashed), IronDB starts empty, because then the log has every change from the start.
- After recovery, IronDB saves right away, so the data file is complete and the log starts empty. The old log is still kept in irondb.wal.old.
- This fixes the v0.8 problem: after a crash during save, the lost Classes table now comes back from the backup.
- Tested: crash now (committed D and an update redone, unfinished E thrown away, rolled back X skipped), crash during save (Classes restored and F and a delete redone), clean restart (no recovery messages), first save crashing with no backup, CREATE inside a committed transaction, and a half-written last log line plus an empty data file.
- Known limitation: if IronDB crashes after a save finishes but before the log is emptied, the next start redoes those changes a second time. The time between those two steps is very short. Checkpoints (a later version) can fix this.

## v0.8

- Added 12. Crash (test) with two choices: 1 = crash now, 2 = crash halfway through saving.
- The crash() function prints a message and calls exit(1) from <cstdlib>. exit() ends the program without running the rest of main, so the save at the end of main never happens and the log is not emptied.
- saveTables got a new parameter, bool crashHalfway = false (a default value, so the old calls did not change). When it is true, it stops after writing half of the tables. out.flush() makes sure that half is really in the file before the crash.
- Crash during save is blocked while a transaction is open, the same rule as 6. Save.
- Tested: crash now in the middle of a transaction (log kept the committed row D and the unfinished row E), crash during save with two tables (irondb.db said 2 tables but only had 1, and the loader warned it was damaged), the blocked case, and an invalid crash type.
- Problem found: after a crash during save, the table that was never written is gone. If you then exit, IronDB saves only the tables it could load, so the lost table is erased for good. The log cannot bring it back, because it only has changes since the last save, not whole tables.

## v0.7

- Added a write-ahead log (WAL): new WriteAheadLog class in WriteAheadLog.h / WriteAheadLog.cpp, and menu option 11. Show Log.
- "Write-ahead" means the change is written to irondb.wal FIRST, and only then made to the tables. If the program dies in between, the log still has it.
- Each log entry is one numbered line: BEGIN, COMMIT, ROLLBACK, CREATE <table> <n> <columns>, INSERT <table> <values>, UPDATE <table> <row> <values>, DELETE <table> <row>.
- A change made outside a transaction is logged as BEGIN, the change, COMMIT, so every change in the log belongs to a transaction. A transaction with no COMMIT at the end never finished.
- The log file is opened with ios::app so new entries go at the end. endl flushes each line to the file right away.
- After a save works, the log is emptied (opening the file without ios::app clears it). If the save fails, the log is kept.
- On startup, leftover entries mean the last run crashed. They are moved to irondb.wal.old with rename() so the next save does not erase them.
- Tested: plain changes, rollback, commit, and a real crash (killed the process with taskkill). After the crash, the committed row D was in the log but missing from irondb.db, and the unfinished row E had no COMMIT. Both were kept in irondb.wal.old on restart.
- Next: replaying the log on startup, so D is put back and E is thrown away automatically.
- Terminal build: "clang++ -std=c++20 main.cpp Table.cpp Column.cpp Transaction.cpp WriteAheadLog.cpp -o build/IronDB"

## v0.6

- Added transactions: 8. Begin Transaction, 9. Commit, 10. Rollback.
- New Transaction class (Transaction.h / Transaction.cpp) keeps an undo log: a growing array of Change entries.
- Each Change remembers the type (create table, insert, update, delete), the table, the row, and a copy of the old row for updates and deletes.
- Rollback goes through the log backwards. Going newest to oldest puts the data back exactly how it was before each change.
- Undo rules: insert -> delete that row, update -> put the old values back, delete -> put the row back at the same spot, create table -> delete the table.
- Added Column::insertValueAt and Table::insertRowAt (the opposite of delete) so a deleted row can be put back. Added Table::copyRow to save a row before it changes.
- Commit saves to irondb.db right away. Save (6) is blocked while a transaction is open so half-done work is never written.
- If you exit with an open transaction, the changes are rolled back first because they were never committed.
- The Change struct holds a pointer to a saved row, so Transaction::clear deletes those arrays. Copying Transaction is turned off like Table and Column.
- Terminal build now needs Transaction.cpp too: "clang++ -std=c++20 main.cpp Table.cpp Column.cpp Transaction.cpp -o build/IronDB"
- Tested: rollback of every change type, mixed changes in one transaction, commit then reopen, exit without commit, and blocked actions (save during a transaction, begin twice, commit/rollback with nothing open).

## v0.5

- Added Delete Row as menu option 7.
- Column::removeValue takes out one value and moves every value after it down one spot, then shrinks the size by one.
- Table::deleteRow calls removeValue on every column so the columns stay lined up, then lowers rowCount.
- Rows are numbered by position, so after a delete the rows below it get new numbers (row 2 becomes row 1, and so on).
- The array keeps its capacity after a delete. It only grows, it never shrinks.
- Tested: deleted the first, middle and last rows, deleted the only row, tried bad row numbers, and checked that deletes are saved and loaded correctly.

## v0.4

- Added save/load. Tables go to irondb.db in the folder you run IronDB from.
- Loads automatically on start, saves on exit and with menu option 6.
- Table::save writes the table name, column count, row count, the column names, then every row.
- loadTable in main.cpp reads it back with >> and rebuilds the table using insertRow.
- Used ofstream and ifstream for the first time. Passing the stream by reference lets each table write to the same file.
- Tested: made two tables, updated a row, quit, reopened, and every table name, column name, and value came back.
- Problem to fix later: if the program crashes while saving, the file can be left half written.

## v0.3

- Added Column and Table classes in their own .h and .cpp files.
- Columns store values in a pointer array that grows when full.
- Adding or updating a row changes every column so they stay the same length.
- Made the menu options work and added Update Row.
- Used (new to me c++ feature) Switch to handle user input for the various table actions 
- If Using VS-Code / Terminal to run use "clang++ -std=c++20 main.cpp Table.cpp Column.cpp -o build/IronDB && ./build/IronDB"
    * I strugled with this for awhile running into linker errors because I was used to the plain main.cpp flow
- Further improvements include:
    * Storing data in arrays so objects can be stored 
    * Adding a way to recover more gracefully from improper input (dont reset user to original "menu")

## v0.2

- Made the menu repeat until the user enters 0.
- Added messages for each menu option.
- Added checks for invalid input and stopped the loop when input ends.
- Added basic comments. Table features still don't work yet.

## v0.1

- Set up the C++ project with CMake.
- Added the IronDB title and a basic menu.
- The menu only prints for now. Nothing is saved yet.