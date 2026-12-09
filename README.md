# IronDB

## 1. Introduction

This document is for CSC2210, Dr. Ukegbu. IronDB is a team project. The team wrote the software in C++.

### 1.1 Purpose

This document tells you how IronDB works. It gives the design, the build procedure, the operation procedure, the
known issues, and the version history.

### 1.2 Scope

This document applies to version 0.13 of the software. The document includes the design of the storage, the
crash recovery, and the index. The document does not include the content of the course submission.

### 1.3 Applicable persons

This document is for these persons:

- The course instructor who examines the software.
- A team member who must build the software or make a change to it.
- A person who wants to know how a small database keeps data safe after a crash.

### 1.4 Abbreviations and terms

| Term | Definition |
|---|---|
| B+ tree | A sorted tree. The leaves hold the data. The other nodes hold only signposts. |
| Checkpoint | The number of a save. Each save adds one to the number. |
| Checksum | A number calculated from every character of a file. The number shows if the file changed. |
| Column store | A layout that keeps the values of one column together. |
| Commit | The operation that makes the changes of a transaction permanent. |
| Entry | One line of the log, or one value and one row number in an index. |
| Internal node | A node of the B+ tree that holds signposts and child pointers. The node does not hold data. |
| Leaf | A node of the B+ tree that holds a value and the row number of that value. |
| Restore point | One COMMIT entry in the history. You can put the tables back to this point. |
| Rollback | The operation that undoes the changes of a transaction. |
| Row number | The position of a row in a table. The number is not permanent. |
| STE | Simplified Technical English, standard ASD-STE100. |
| Transaction | A group of changes. The group is complete, or the group does not occur. |
| WAL | Write-ahead log. IronDB writes each change to this log before it makes the change. |

### 1.5 List of figures

| Figure | Title | Section |
|---|---|---|
| Figure 1 | Components and files | 3.1 |
| Figure 2 | Save procedure | 3.5 |
| Figure 3 | Startup and crash recovery | 3.6 |
| Figure 4 | Transaction states | 3.7 |
| Figure 5 | A B+ tree with 13 values | 3.11 |
| Figure 6 | The chain of leaves | 3.11 |
| Figure 7 | A leaf split | 3.11 |
| Figure 8 | Class diagram | 3.13 |

## 2. Description

IronDB is a database that you operate from a numbered menu in a terminal. You make tables, put rows in them, and
search them. The software writes the tables to a file. The software reads the file again at the next start.

The important function of IronDB is safety. The software writes each change to a log file before it makes the
change. If the power stops, the log still holds the change. At the next start, IronDB reads the log and makes the
changes again. The software also keeps a backup of the last save that finished, and it puts a checksum at the end
of each save. Therefore IronDB finds a file that is not complete, or a file that a person changed by hand.

IronDB also keeps a history of every change since the start. You can put the tables back to the condition at any
earlier commit.

Version 0.13 adds an index. An index is a B+ tree on one column. A search with an index looks at approximately
10 nodes. A search with no index reads every row. The speed test in section 7.5 shows the difference.

## 3. Design

### 3.1 Components

Figure 1 gives the components of the software and the files on disk. An arrow shows that a component uses a
different component or a file.

![Figure 1. Components and files](docs/images/fig1-components.png)

*Figure 1. Components and files. The `main.cpp` file holds the menu. The classes hold the data and the rules.*

### 3.2 How a table holds the data

A `Column` object holds one array of strings. The array grows. When the array becomes full, the `grow()` method
makes a new array of twice the size and copies the values.

A `Table` object holds an array of `Column` objects. Each column has the same quantity of values. Therefore
row 3 is the value at position 3 of every column. This layout is a column store.

Every value is a `std::string`. The software has no column types.

A row number is a position. The `deleteRow()` method removes the value at that position from every column and
moves the later values down one position. Therefore the rows after a delete get new numbers.

### 3.3 The data file

The data file is `irondb.db`. The file is plain text. The first line gives the quantity of tables. Then each
table gives its name, its quantity of columns, its quantity of rows, the column names, and the rows. The file
ends with the checkpoint line and the checksum line.

```
1
items 3 5
code kind score
w1 alpha 3.9
w2 beta 3.5
w3 beta 3.5
w4 alpha 3.1
w5 gamma 3.2
CHECKPOINT 5
CHECKSUM 402095
```

### 3.4 The write-ahead log

The log file is `irondb.wal`. Each line is one entry with a number. The first line gives the checkpoint that the
log starts after. A change that a person makes outside a transaction gets a BEGIN entry and a COMMIT entry.
Therefore every change in the log is part of a transaction. A COMMIT entry also holds the time in seconds
since 1970.

This example is the `irondb.wal` file after the crash of section 7.4.

```
0 CHECKPOINT 3
1 BEGIN
2 INSERT items w5 gamma 3.2
3 COMMIT 1796789283
```

The entry types are BEGIN, COMMIT, ROLLBACK, CREATE, INSERT, UPDATE, DELETE, RESET and SNAPSHOT.

### 3.5 Save procedure

Figure 2 gives the save procedure. The order of the steps is important. A save that stopped early holds fewer
tables than its own first line says, or it stops in the middle of a row. Therefore the loader finds the end of
the file too early and refuses the file. The backup of the last save that finished is still correct.

The checksum goes on last, after the tables and after the checkpoint line. Therefore the checksum covers all of
them.

![Figure 2. Save procedure](docs/images/fig2-save.png)

*Figure 2. Save procedure. The log goes to the history before the software empties the log.*

### 3.6 Startup and crash recovery

Figure 3 gives the procedure at the start of the program. A data file with no CHECKSUM line still loads. The
software gives a note that it could not examine the file (see KI-02).

![Figure 3. Startup and crash recovery](docs/images/fig3-startup.png)

*Figure 3. Startup and crash recovery. The software loads the backup if the data file is not correct.*

The `WriteAheadLog::recover()` method reads the log two times. The first time counts the entries. The second time
puts the entries in an array. Then the method examines the array from the first entry to the last entry. The
method makes the changes of a transaction again only when it finds the COMMIT entry of that transaction. A
transaction with no COMMIT entry did not finish, thus the method throws it away. A transaction with a ROLLBACK
entry was undone on purpose, thus the method does not do it again.

### 3.7 Transactions

Figure 4 gives the states of a transaction.

![Figure 4. Transaction states](docs/images/fig4-transaction.png)

*Figure 4. Transaction states. The software undoes an open transaction before it closes.*

The `Transaction` class keeps an undo log. Each entry holds the type of the change, the table, the row, and a
copy of the row before an update or a delete. The `rollback()` method examines the undo log from the last entry
to the first entry. The method puts the data back exactly as it was before each change.

### 3.8 Checksums

The `checksumOf()` function adds the code of each character. The function multiplies each code by its position.
Without the position, the text "SE" and the text "ES" give the same result. The function keeps the result small
with the modulo operator.

The `checkFile()` function calculates the checksum of a file again and compares the two numbers. The function
gives one of three results: `CHECKSUM_OK`, `CHECKSUM_MISSING` or `CHECKSUM_WRONG`. A result of `CHECKSUM_WRONG`
makes the software use the backup. A result of `CHECKSUM_MISSING` does not. A file from before v0.10 has no
checksum line, thus the software loads it and gives a note (see KI-02).

### 3.9 Checkpoints

Each save gets the next number. The save writes `CHECKPOINT n` in the data file. The log starts with the
checkpoint that it comes after.

This number prevents one fault. If the software stopped after a save finished but before the log was empty, the
old recovery made those changes a second time. Now the recovery compares the two numbers. If the log is older
than the data file, the changes are already in the data file, thus the recovery does nothing.

### 3.10 History, restore and compaction

The history file is `irondb.history`. Before the software empties the log, it adds the log entries to the end of
the history. The software never empties the history. Therefore the history holds every committed change since
the start.

A restore point is one COMMIT entry in the history. To restore, the software replays the history from the start
into a new array of tables and stops after the COMMIT that you selected. The restore is a normal transaction in
the log. Therefore a crash during a restore is recovered like any other crash, and you can undo a restore.

Compaction makes the history smaller. The software replays the history up to the point that you select and
writes one SNAPSHOT transaction for that condition. The entries after that point stay.

### 3.11 The B+ tree index

An index is a B+ tree on one column of one table. A leaf holds a value and the row number of that value. An
internal node holds only signposts. The signposts tell the search which child to go down.

Figure 5 gives the tree for the 13 values 10, 20, 30 and so on to 130, with four keys in each node. This figure
agrees with the output of menu option 17 in section 7.3.

![Figure 5. A B+ tree with 13 values](docs/images/fig5-bplustree.png)

*Figure 5. A B+ tree with 13 values. Every leaf is at the same depth.*

The leaves have a `next` pointer. Figure 6 gives the chain. A range search goes down to the first leaf one time
and then follows the chain. The search does not go back up to a parent.

![Figure 6. The chain of leaves](docs/images/fig6-leaf-chain.png)

*Figure 6. The chain of leaves. The green leaves hold the values from 40 to 90.*

The search for the values from 40 to 90 visits five nodes, and the listing in section 7.3 gives this quantity.
The search goes down to the leaf `10 20 30` first, because the signpost 40 in the root belongs to a row with a
higher number than the row that the search starts from. Then the search follows the chain through the three
leaves after it. The search stops at the value 100.

Each node holds its keys in an array with one spare position. Therefore a node can hold one key too many for a
short time. The software puts the new key in the node first. Then the software splits the node. Figure 7 gives a
leaf split.

![Figure 7. A leaf split](docs/images/fig7-leaf-split.png)

*Figure 7. A leaf split. The first key of the right leaf goes up to the parent. The leaf keeps the key.*

A leaf split copies the key up, because the leaf still holds the data. An internal split moves its middle key up,
because an internal key is only a signpost. If the root splits, the software makes a new root. This operation is
the only operation that makes the tree higher. Therefore every leaf stays at the same depth.

The index has two rules for the order of the values:

- The `compareKeys()` function compares two values as numbers when both values are numbers. The function compares
  all other values as text. All numbers come before all words. A different rule gives an order that contradicts
  itself: "9" is less than "10" as numbers, "10" is less than "1a" as text, and "1a" is less than "9" as text.
- A column such as `gpa` holds the same value in many rows. Therefore the tree uses the value and the row number
  together. No two entries are the same.

The `validate()` method examines every rule of the tree: the quantity of keys in each node, the order of the keys,
the signposts, the depth of each leaf, and the chain of leaves. The method gives a message for the rule that is
not correct.

### 3.12 Class responsibilities

| Item | Function |
|---|---|
| `Column` | Holds the values of one column in an array that grows. |
| `Table` | Holds an array of `Column` objects. Gives the row operations and writes itself to the save file. |
| `Transaction` | Holds the undo log and undoes the changes in the opposite order. |
| `WriteAheadLog` | Writes the log, adds the log to the history, recovers after a crash, and gives the restore and the compaction. |
| `Checksum` | Calculates a checksum, adds the checksum line, and examines a file. |
| `BPlusNode` | One node of the index. Holds the keys, the row numbers, the children, and the `next` pointer. |
| `BPlusTree` | One index on one column. Gives insert, search, range search, print and validate. |
| `main.cpp` | Holds the menu, the array of tables, the array of indexes, the save procedure and the load procedure. |

The `Column`, `Table`, `Transaction`, `WriteAheadLog`, `BPlusNode` and `BPlusTree` classes own memory. Therefore
each of these classes has `= delete` on the copy constructor and on the assignment operator.

### 3.13 Class diagram

![Figure 8. Class diagram](docs/images/fig8-classes.png)

*Figure 8. Class diagram. A solid diamond shows that a class owns the other objects.*

## 4. File structure

```
CMakeLists.txt           The build file
main.cpp                 The menu, the table array, the index array, save and load
Table.h / Table.cpp      One table: an array of columns and the row operations
Column.h / Column.cpp    One column: an array of strings that grows
Transaction.h / .cpp     The undo log for commit and rollback
WriteAheadLog.h / .cpp   The log, the history, the recovery, the restore and the compaction
Checksum.h / .cpp        checksumOf, addChecksum and checkFile
BPlusTree.h / .cpp       BPlusNode and BPlusTree: the index
NOTES.md                 The engineering notes for each version
README.md                This document
docs/mermaid/            The Mermaid source of each figure
docs/images/             The figures as PNG files
```

The software makes these files when it operates. The `.gitignore` file holds all of them.

```
irondb.db            The tables
irondb.db.bak        A copy of the last save that finished
irondb.db.damaged    A copy of a data file that was not correct
irondb.wal           The write-ahead log
irondb.wal.old       The log that was left after a crash
irondb.history       Every committed change since the start
irondb.history.old   The history before the last compaction
```

## 5. Authors and responsibilities

Aditya Miriyala, Liam Salas, Khushal Lingamaneni, Koushik Cherukuri.

The table comes from the commit history and from the `Last Modifier` line of each file. The two sources do not
agree about `Transaction.h` and `Transaction.cpp`: the header gives L. Salas, and the commit for v0.6 is from
K. Lingamaneni. The table follows the commit history. The team must confirm this row.

| Author | Version | Responsibility | Applicable files |
|---|---|---|---|
| A. Miriyala | v0.1, v0.2 | The project setup and the first menu | `CMakeLists.txt`, `main.cpp` |
| L. Salas | v0.3 | The table system and the file headers | `Column.h/.cpp`, `Table.h/.cpp`, `main.cpp` |
| K. Lingamaneni | v0.4 to v0.12 | Save and load, delete row, transactions, the log, the crash command, the recovery, the checksums, the restore and the checkpoints | `Transaction.h/.cpp`, `WriteAheadLog.h/.cpp`, `Checksum.h/.cpp`, `main.cpp` |
| K. Cherukuri | v0.13 | The B+ tree index, the index menu options and the speed test | `BPlusTree.h/.cpp`, `Table.h/.cpp`, `main.cpp` |

## 6. Build and run procedure

### 6.1 Necessary items

| Item | Requirement |
|---|---|
| Compiler | A C++20 compiler. The team used g++ and clang++. |
| CMake | Version 3.20 or higher. |
| Terminal | Any terminal. The software has no graphical interface. |

### 6.2 Procedure with CMake

1. Make sure that the current folder is the project root folder.
2. Make the build files and build the software:

   ```bash
   cmake -S . -B build
   cmake --build build
   ```

3. Start the software:

   ```bash
   ./build/IronDB
   ```

If CMake does not find a compiler, give the compiler to CMake. This example uses the MinGW compiler of CLion on
Windows:

```bash
cmake -S . -B build -G "MinGW Makefiles" \
      -DCMAKE_CXX_COMPILER="C:/Program Files/JetBrains/CLion 2026.2.2/bin/mingw/bin/g++.exe" \
      -DCMAKE_MAKE_PROGRAM="C:/Program Files/JetBrains/CLion 2026.2.2/bin/mingw/bin/mingw32-make.exe"
```

### 6.3 Procedure with one compiler command

A new clone has no `build` folder, thus you must make it first.

```bash
mkdir -p build
g++ -std=c++20 main.cpp BPlusTree.cpp Table.cpp Column.cpp Transaction.cpp \
    WriteAheadLog.cpp Checksum.cpp -o build/IronDB
```

Use `clang++` in place of `g++` if you prefer that compiler. Each new source file must go in this command and in
`CMakeLists.txt`.

### 6.4 Caution about the data files

**CAUTION: IronDB reads and writes its files in the folder that you start it from.** To make a test, copy the
program to an empty folder and start it there. If you start the program in the project folder, the program
changes the `irondb.db`, `irondb.wal` and `irondb.history` files in that folder.

Do not put a file with the name `irondb.*` in the repository.

## 7. Operation

The menu shows the version and the options. If a transaction is open, the menu also shows the quantity of changes
that are not committed.

### 7.1 Menu options

| Option | Function |
|---|---|
| 1. Create Table | Makes a table. You give the name, the quantity of columns and each column name. |
| 2. Insert Row | Adds a row at the end of a table. |
| 3. Show Table | Prints the rows of a table with their row numbers. |
| 4. List Tables | Prints each table with its quantity of columns and rows. |
| 5. Update Row | Changes every value of one row. |
| 6. Save | Writes the tables to `irondb.db`. The option is not available while a transaction is open. |
| 7. Delete Row | Removes one row. The rows after it move up one position. |
| 8. Begin Transaction | Starts a transaction. |
| 9. Commit | Keeps the changes of the transaction and saves. |
| 10. Rollback | Undoes the changes of the transaction. |
| 11. Show Log | Prints the entries of `irondb.wal`. |
| 12. Crash (test) | Stops the software on purpose. Choice 1 stops it at once. Choice 2 stops it in the middle of a save. |
| 13. Restore to Time | Shows the restore points and puts the tables back to the point that you select. |
| 14. Compact History | Merges the restore points up to the point that you select into one snapshot. |
| 15. Create Index | Builds a B+ tree index on one column of one table. |
| 16. Find (index) | Searches for one value or for a range. The option uses an index if an index is available. |
| 17. Show Index | Prints the tree one level at a time and the result of `validate()`. |
| 18. Speed Test | Compares a search with an index and a search with no index. |
| 0. Exit | Saves and closes. An open transaction is undone first. |

Each listing in the sections that follow is one session with the program. The lines that you type are shown
after the prompt that asks for them. The menu itself repeats after every option, and it is removed from the
listings.

### 7.2 Example: make a table and save it

This session makes a table, puts four rows in it, saves, and prints the table. The listing gives the first row
only. The other three rows use the same option.

```
Enter your choice: 1
Table name: items
Number of columns: 3
Column 1 name: code
Column 2 name: kind
Column 3 name: score
Created table items.

Enter your choice: 2
Table name: items
code: w1
kind: alpha
score: 3.9
Row added.

Enter your choice: 6
Saved 1 table(s) to irondb.db.

Enter your choice: 3
Table name: items
Table: items
row | code | kind | score
0 | w1 | alpha | 3.9
1 | w2 | beta | 3.5
2 | w3 | beta | 3.5
3 | w4 | alpha | 3.1
```

### 7.3 Example: an index and a search

This example uses a table with the 13 values of Figure 5. Option 17 prints the same tree.

```
Enter your choice: 15
Table name: nums
Column name: v
Built an index on nums.v over 13 row(s).

Enter your choice: 17
1. nums.v
Pick an index (0 to cancel): 1
Index on nums.v (13 entries, up to 4 keys per node)
Level 0: [40 70 100]
Level 1: [10 20 30] [40 50 60] [70 80 90] [100 110 120 130]
validate(): OK

Enter your choice: 16
Table name: nums
Column name: v
1. equals
2. between
Pick a search: 2
From: 40
To: 90
Used the index on nums.v. Nodes visited: 5.
row 3 | 40
row 4 | 50
row 5 | 60
row 6 | 70
row 7 | 80
row 8 | 90
6 row(s) found.
```

If the column has no index, the software reads every row and gives a message.

```
Enter your choice: 16
Table name: items
Column name: kind
1. equals
2. between
Pick a search: 1
Value: beta
There is no index on items.kind, so all 4 row(s) were checked. Build one with 15.
row 1 | w2 | beta | 3.5
row 2 | w3 | beta | 3.5
2 row(s) found.
```

### 7.4 Example: a crash and the recovery

First, add a row and then stop the software with option 12.

```
Enter your choice: 2
Table name: items
code: w5
kind: gamma
score: 3.2
Row added.

Enter your choice: 12
1. Crash now (nothing is saved)
2. Crash in the middle of saving
Pick a crash: 1

*** CRASH! IronDB stopped without saving. ***
Start IronDB again to see what was left behind.
```

The save did not occur. The new row is in the log only. Start the software again.

```
Loaded 1 table(s) from irondb.db.
Recovering: IronDB did not exit cleanly. The log has 3 entries.
  Redid 1 committed transaction(s) (1 change(s)).
  Threw away 0 unfinished transaction(s).
  The old log was kept in irondb.wal.old so you can look at it.
Saved 1 table(s) to irondb.db.
Recovery finished.

Enter your choice: 3
Table name: items
Table: items
row | code | kind | score
0 | w1 | alpha | 3.9
1 | w2 | beta | 3.5
2 | w3 | beta | 3.5
3 | w4 | alpha | 3.1
4 | w5 | gamma | 3.2
```

The row `w5` is in the table again.

### 7.5 Example: the speed test

Option 18 makes a table of 100,000 rows in memory only. The table does not go in the save file, the log or the
history. The test does the same 1,000 searches two times.

```
Enter your choice: 18
Building a temporary table of 100000 rows of random numbers in memory...
Building the index...
Running 1000 lookups the slow way...
Running the same 1000 lookups with the index...

Rows: 100000   Lookups: 1000
Building the index took 1443 ms (once).
Full scan: 61721 ms, 4037 row(s) found.
B+ tree:   23 ms, 4037 row(s) found.
A full scan reads all 100000 rows every single time.
The index visited 10 node(s) per lookup on average.
The temporary table and its index were deleted.
```

The two searches must find the same quantity of rows. If the quantity is different, one of the two searches is
not correct and the times have no value. The team built this software with no optimization, thus a different
build gives smaller times. The difference between the two times is the result of the test.

## 8. Design evaluation

### 8.1 Advantages

- The software writes each change to the log before it makes the change. Therefore no committed change is lost.
- The software keeps a backup of the last save that finished. A save that stops in the middle does not destroy
  the data.
- The checksum finds a file that a person changed by hand and a file that is not complete.
- The checkpoint number prevents a change that occurs two times after a crash.
- The history gives a restore to any earlier commit, and the compaction keeps the history small.
- The index made the search approximately 2,700 times faster in the test of section 7.5.
- The files are plain text. You can read them with a text editor, which makes a test easy.

### 8.2 Disadvantages

- The software holds all the tables in memory. Each save writes all the tables again. A large database is not
  possible.
- A row number is a position, not a permanent identity. Therefore a delete changes the number of the rows after
  it, and an index is not correct after a change.
- Every value is a `std::string`. The software has no column types, thus it cannot prevent a letter in a number
  column.
- The quantity of tables and the quantity of indexes have a limit at build time.
- A restore replays the history from the start. The time increases with the age of the database.
- The software has no automatic tests. The team examined each version by hand with the menu.

## 9. Known issues

| ID | Issue | Effect |
|---|---|---|
| KI-01 | The software reads a value with `cin >>`, which stops at a space. | A value with a space goes in more than one column. The value "New York SWE" gives the three values "New", "York" and "SWE". |
| KI-02 | A person can remove the CHECKSUM line by hand. | The file then looks like a file from before v0.10. The software loads the file and does not examine it. |
| KI-03 | The software can stop inside `clear()`, after the log went to the history but before the log was empty. | The history then holds those entries two times. The data file is still correct. The time between the two steps is very short. |
| KI-04 | An index does not follow a change to its table. | The software removes the index after an insert, an update, a delete, a rollback or a restore, and gives a message. You must build the index again with option 15. |
| KI-05 | The software keeps an index in memory only. | Each index is gone after a restart. |
| KI-06 | The `rand()` function of this compiler gives a maximum value of 32767. | The 100,000 rows of the speed test hold approximately 32,000 different values. Therefore the test finds 4,037 rows and not approximately 1,000 rows. The result of the test does not change. |
| KI-07 | `MAX_TABLES` and `MAX_INDEXES` have the value 10. | The software cannot hold more than 10 tables or 10 indexes. To change the limit, you must build the software again. |
| KI-08 | The project has no automatic tests. | The team confirmed each version by hand with the menu. |

## 10. Planned improvements

1. Version 0.14: add delete to the B+ tree with borrow and merge, keep each index correct after every change, and
   write the indexes to `irondb.idx` with a checksum. Then an index is correct after a crash.
2. Put quotation marks around a value in the save file and the log. Then a value can have a space (KI-01).
3. Give each column a type. Then the software can refuse a value that is not correct.
4. Add automatic tests for the B+ tree and for the recovery (KI-08).
5. Make the table array and the index array grow, as the `Column` class does (KI-07).

## 11. Version history

| Version | What the version added |
|---|---|
| v0.13 | The B+ tree index. Options 15, 16, 17 and 18 build an index, search it, print it and compare its speed with a full scan. |
| v0.12 | Checkpoints and compaction. Each save gets a number, thus the recovery does not make a change two times. Option 14 makes the history smaller. |
| v0.11 | Point-in-time restore. Option 13 shows a restore point for each commit and puts the tables back to that point. |
| v0.10 | Checksums. Each save ends with a CHECKSUM line, thus the software finds a file that changed. |
| v0.9 | Automatic crash recovery. The software replays the log at the start and keeps a backup of each save. |
| v0.8 | The crash command. Option 12 stops the software on purpose, at once or in the middle of a save. |
| v0.7 | The write-ahead log. The software writes each change to `irondb.wal` before it makes the change. Option 11 prints the log. |
| v0.6 | Transactions. Options 8, 9 and 10 start a transaction, keep the changes, or undo the changes. |
| v0.5 | Delete Row. Option 7 removes a row and moves the rows after it up one position. |
| v0.4 | Save and load. The tables go to `irondb.db` and come back at the next start. |
| v0.3 | The table system. Options 1 to 5 make a table, add a row, show a table, list the tables and change a row. |
| v0.2 | The menu repeats until you select 0, and it refuses input that is not correct. |
| v0.1 | The project setup with CMake and the title. |

The `NOTES.md` file gives the engineering notes for each version. The notes include the problems that the team
found during the tests and the limitations of each version.

## 12. Acknowledgment

The team thanks Dr. Ukegbu and the CSC2210 course for the assignment.

## 13. References

| ID | Reference |
|---|---|
| R-01 | Silberschatz, A., Korth, H., and Sudarshan, S. *Database System Concepts.* McGraw-Hill. B+ tree indexes and recovery. |
| R-02 | Comer, D. (1979). "The Ubiquitous B-Tree." *ACM Computing Surveys*, 11(2), 121 to 137. |
| R-03 | Mohan, C., Haderle, D., Lindsay, B., Pirahesh, H., and Schwarz, P. (1992). "ARIES: A Transaction Recovery Method Supporting Fine-Granularity Locking and Partial Rollbacks Using Write-Ahead Logging." *ACM Transactions on Database Systems*, 17(1), 94 to 162. |
| R-04 | Hellerstein, J., Stonebraker, M., and Hamilton, J. (2007). "Architecture of a Database System." *Foundations and Trends in Databases*, 1(2). |
| R-05 | ASD-STE100, Simplified Technical English. Specification for the preparation of technical documentation. |
| R-06 | CMake documentation. https://cmake.org/documentation/ |
| R-07 | cppreference.com. C++ standard library reference. https://en.cppreference.com/ |
