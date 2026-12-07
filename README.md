# IronDB

A small database project I'm building in C++ to learn how databases work.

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

Next up: delete rows.