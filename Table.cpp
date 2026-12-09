/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas, Koushik Cherukuri
Last Modified: 2026-12-08
**/

#include "Table.h"
#include <iostream>
using namespace std;

Table::Table(const string& tableName, const string* columnNames, int numColumns) {
    name = tableName;
    columnCount = numColumns;
    columns = new Column[columnCount];
    for (int i = 0; i < columnCount; i++) {
        columns[i].setName(columnNames[i]);
    }
}

Table::~Table() {
    delete[] columns;
}

string Table::getName() const {
    return name;
}

int Table::getColumnCount() const {
    return columnCount;
}

int Table::getRowCount() const {
    return rowCount;
}

string Table::getColumnName(int index) const {
    if (index < 0 || index >= columnCount) {
        return "";
    }
    return columns[index].getName();
}

// Returns the position of a column, or -1 if there is no column with that name.
// An index is asked for by column name, so it needs a way to turn that into a number.
int Table::findColumn(const string& columnName) const {
    for (int i = 0; i < columnCount; i++) {
        if (columns[i].getName() == columnName) {
            return i;
        }
    }
    return -1;
}

// Returns one single value. copyRow copies the whole row, which is wasteful
// when an index only needs the value in one column.
string Table::getValue(int row, int column) const {
    if (row < 0 || row >= rowCount || column < 0 || column >= columnCount) {
        return "";
    }
    return columns[column].getValue(row);
}

void Table::insertRow(const string* rowValues) {
    // Every column gets a value so they all stay the same length.
    for (int i = 0; i < columnCount; i++) {
        columns[i].addValue(rowValues[i]);
    }
    rowCount++;
}

bool Table::updateRow(int row, const string* rowValues) {
    if (row < 0 || row >= rowCount) {
        return false;
    }
    for (int i = 0; i < columnCount; i++) {
        columns[i].setValue(row, rowValues[i]);
    }
    return true;
}

bool Table::deleteRow(int row) {
    if (row < 0 || row >= rowCount) {
        return false;
    }
    // Remove the value from every column so they all stay the same length.
    for (int i = 0; i < columnCount; i++) {
        columns[i].removeValue(row);
    }
    rowCount--;
    return true;
}

// Puts a whole row back at a position. Used to undo a delete.
bool Table::insertRowAt(int row, const string* rowValues) {
    if (row < 0 || row > rowCount) {
        return false;
    }
    for (int i = 0; i < columnCount; i++) {
        columns[i].insertValueAt(row, rowValues[i]);
    }
    rowCount++;
    return true;
}

// Returns a new array with a copy of one row's values.
// The caller owns the array and must delete[] it.
string* Table::copyRow(int row) const {
    string* rowValues{new string[columnCount]};
    for (int i = 0; i < columnCount; i++) {
        rowValues[i] = columns[i].getValue(row);
    }
    return rowValues;
}

void Table::print() const {
    cout << "Table: " << name << "\n";
    cout << "row";
    for (int i = 0; i < columnCount; i++) {
        cout << " | " << columns[i].getName();
    }
    cout << "\n";

    for (int row = 0; row < rowCount; row++) {
        cout << row;
        for (int i = 0; i < columnCount; i++) {
            cout << " | " << columns[i].getValue(row);
        }
        cout << "\n";
    }

    if (rowCount == 0) {
        cout << "(no rows)\n";
    }
}

// Writes the table to the save file. The layout is:
// name, column count, row count, then the column names, then every row.
void Table::save(ofstream& out) const {
    out << name << " " << columnCount << " " << rowCount << endl;
    for (int i = 0; i < columnCount; i++) {
        out << columns[i].getName() << " ";
    }
    out << endl;
    for (int row = 0; row < rowCount; row++) {
        for (int i = 0; i < columnCount; i++) {
            out << columns[i].getValue(row) << " ";
        }
        out << endl;
    }
}
