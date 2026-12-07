# Notes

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