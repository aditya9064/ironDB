# IronDB

A small database project I'm building in C++ to learn how databases work.

## v0.13

Looking for a value no longer means reading every row. Pick 15. Create Index, give a table and a column, and IronDB builds a B+ tree index on it: a sorted tree that remembers which row each value is in. Then 16. Find (index) searches it, either for one exact value or for everything between two values, and tells you how many nodes it had to look at. With no index on that column it falls back to checking every row and says so, so you can see the difference. 17. Show Index draws the tree one level at a time and checks that it still follows all its own rules. 18. Speed Test makes a throwaway table of 100,000 random numbers and runs the same 1,000 lookups both ways, so you can watch the index win by a mile.

An index remembers row numbers, and row numbers are just positions, so changing a table moves them. For now an index on a table you change is thrown away with a message, and you build it again with 15. Keeping indexes in step with every change, and saving them so they survive a crash, is v0.14.

## v0.12

Every save now gets a number, called a checkpoint, which is written into `irondb.db`. The log's first line says which save it starts after. If IronDB crashes after a save finished but before the log was emptied, the log is older than the data file, so IronDB knows those changes are already saved and does not redo them a second time. The history can also be made smaller now: pick 14. Compact History and choose a restore point. Every point up to it is merged into one snapshot of the tables, so the file is smaller and restores do not have to replay everything from the very start.

## v0.11

You can now go back in time. Pick 13. Restore to Time to see a list of restore points, one for every commit, with the date and time it happened and what it changed. Pick one and IronDB puts every table back exactly how it was right after that commit. This works because the log is no longer thrown away when you save. Its entries are added to `irondb.history` first, which keeps every committed change from the start. A restore is itself one more commit in the history, so you can undo a restore by restoring to the point just before it.

## v0.10

IronDB can now tell when its save file was damaged or edited by hand. Every save ends with a `CHECKSUM` line, which is a number worked out from every character in the file. When IronDB starts, it works the number out again. If even one character changed, the numbers do not match, so IronDB does not trust the file. It loads the backup and replays the log instead, the same way it recovers from a crash. The bad file is kept in `irondb.db.damaged` so you can look at it.

## v0.9

IronDB now fixes itself after a crash. When it starts, it reads any entries left in the log and redoes every transaction that reached COMMIT. Transactions that never finished are thrown away, and rolled back ones are skipped. Every save also keeps a copy of itself in `irondb.db.bak`. If a crash leaves `irondb.db` half written, IronDB loads the backup and then replays the log on top of it, so no committed change is lost. Try it with 12. Crash (test).

## v0.8

You can now crash IronDB on purpose to test it: pick 12. Crash (test). Choice 1 stops IronDB right away without saving, like pulling the plug. Choice 2 stops it halfway through saving, so `irondb.db` is left half written. Start IronDB again to see what was left behind in the log and the data file.

## v0.7

IronDB now keeps a write-ahead log in `irondb.wal`. Every change is written to the log *before* it is made to the tables, so if IronDB crashes, the log still shows what happened since the last save. Pick 11. Show Log to see it. Saving empties the log, because the data file then has every change in it. If IronDB finds leftover log entries when it starts, it means the last run crashed, and those entries are moved to `irondb.wal.old` instead of being lost.

## v0.6

You can now group changes into a transaction. Pick 8. Begin Transaction, make some changes, then pick 9. Commit to keep them all (and save them) or 10. Rollback to undo them all. Changes that are never committed are undone when you exit.

## v0.5

You can now delete a row (7. Delete Row). The value at that row is removed from every column, and the rows after it move up one spot so all columns stay the same length.

## v0.4

Tables are now saved to `irondb.db`. IronDB loads that file when it starts and saves when you exit (or pick 6. Save), so your tables, columns, and rows come back after a restart.

## v0.3

You can now create tables, add rows, update rows, and show or list tables. Each table stores its data in columns, and adding or updating a row changes every column at once. In v0.3, data was only kept while the program ran.

## Run it

You need CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build
./build/IronDB
```

That finishes "Indestructible IronDB": crash recovery, checksums, point-in-time restore, and checkpoints.