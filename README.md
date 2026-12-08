# IronDB

A small database project I'm building in C++ to learn how databases work.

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

Next up: point-in-time restore, so you can roll the database back to how it was at an earlier time.