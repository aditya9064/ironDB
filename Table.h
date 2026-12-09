/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas, Koushik Cherukuri
Last Modified: 2026-12-08
**/

#ifndef TABLE_H
#define TABLE_H

#include <fstream>
#include <string>
#include "Column.h"

class Table {
public:
    Table(const std::string& tableName, const std::string* columnNames, int numColumns);
    ~Table();
    Table(const Table&) = delete;
    Table& operator=(const Table&) = delete;

    std::string getName() const;
    int getColumnCount() const;
    int getRowCount() const;
    std::string getColumnName(int index) const;
    int findColumn(const std::string& columnName) const;
    std::string getValue(int row, int column) const;
    void insertRow(const std::string* rowValues);
    bool updateRow(int row, const std::string* rowValues);
    bool deleteRow(int row);
    bool insertRowAt(int row, const std::string* rowValues);
    std::string* copyRow(int row) const;
    void print() const;
    void save(std::ofstream& out) const;

private:
    std::string name;
    Column* columns{nullptr};
    int columnCount{0};
    int rowCount{0};
};

#endif
