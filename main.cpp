/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas, Aditya Miriyala
Last Modified: 2026-12-06
**/

#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include "Table.h"
#include "Transaction.h"
using namespace std;

const int MAX_TABLES{10};
const string DATA_FILE{"irondb.db"};

// Keeps asking until the user enters a number. Returns false if input ends.
bool readInt(int& value) {
    while (!(cin >> value)) {
        if (cin.eof()) {
            return false;
        }
        cout << "Invalid input. Please enter a number: ";
        cin.clear(); // Reset the input error.
        cin.ignore(numeric_limits<streamsize>::max(), '\n'); // Skip the bad input.
    }
    return true;
}

Table* findTable(Table* tables[], int count, const string& name) {
    for (int i = 0; i < count; i++) {
        if (tables[i]->getName() == name) {
            return tables[i];
        }
    }
    return nullptr;
}

// Asks for a table name and returns that table, or nullptr if it is not found.
Table* askForTable(Table* tables[], int count) {
    string name;
    cout << "Table name: ";
    cin >> name;
    Table* table{findTable(tables, count, name)};
    if (table == nullptr) {
        cout << "No table named " << name << ".\n";
    }
    return table;
}

// Asks for one value per column. 
string* askForRow(Table* table) {
    string* values{new string[table->getColumnCount()]};
    for (int i = 0; i < table->getColumnCount(); i++) {
        cout << table->getColumnName(i) << ": ";
        cin >> values[i];
    }
    return values;
}

// Saves every table to DATA_FILE. The first line is the number of tables.
void saveTables(Table* tables[], int count) {
    ofstream out(DATA_FILE);
    if (!out) {
        cout << "Could not save to " << DATA_FILE << ".\n";
        return;
    }
    out << count << endl;
    for (int i = 0; i < count; i++) {
        tables[i]->save(out);
    }
    out.close();
    cout << "Saved " << count << " table(s) to " << DATA_FILE << ".\n";
}

// Reads one table from the file. Returns nullptr if the file is broken.
Table* loadTable(ifstream& in) {
    string name;
    int numColumns{0};
    int numRows{0};
    in >> name >> numColumns >> numRows;
    if (!in || numColumns < 1 || numRows < 0) {
        return nullptr;
    }

    string* columnNames{new string[numColumns]};
    for (int i = 0; i < numColumns; i++) {
        in >> columnNames[i];
    }
    Table* table{new Table(name, columnNames, numColumns)};
    delete[] columnNames;

    string* values{new string[numColumns]};
    for (int row = 0; row < numRows; row++) {
        for (int i = 0; i < numColumns; i++) {
            in >> values[i];
        }
        table->insertRow(values);
    }
    delete[] values;

    // If we ran out of file part way through, the table is incomplete.
    if (!in) {
        delete table;
        return nullptr;
    }
    return table;
}

// Loads saved tables into the array and returns how many were loaded.
// If there is no save file yet, nothing is loaded.
int loadTables(Table* tables[]) {
    ifstream in(DATA_FILE);
    if (!in) {
        return 0;
    }
    int count{0};
    in >> count;

    int loaded{0};
    while (loaded < count && loaded < MAX_TABLES) {
        Table* table{loadTable(in)};
        if (table == nullptr) {
            cout << "Warning: " << DATA_FILE << " looks damaged. Some tables could not be loaded.\n";
            break;
        }
        tables[loaded] = table;
        loaded++;
    }
    in.close();
    return loaded;
}

int main() {
    Table* tables[MAX_TABLES]{};
    int tableCount{loadTables(tables)};
    if (tableCount > 0) {
        cout << "Loaded " << tableCount << " table(s) from " << DATA_FILE << ".\n";
    }

    Transaction transaction;

    // Keep showing the menu until the user picks 0.
    int choice{-1};
    while (choice != 0) {
        cout << "\n====================\n";
        cout << "    IRONDB v0.6\n";
        cout << "====================\n";
        if (transaction.isActive()) {
            cout << "[Transaction open: " << transaction.getChangeCount() << " change(s) not committed]\n";
        }
        cout << "1. Create Table\n";
        cout << "2. Insert Row\n";
        cout << "3. Show Table\n";
        cout << "4. List Tables\n";
        cout << "5. Update Row\n";
        cout << "6. Save\n";
        cout << "7. Delete Row\n";
        cout << "8. Begin Transaction\n";
        cout << "9. Commit\n";
        cout << "10. Rollback\n";
        cout << "0. Exit" << endl; // force buffer flush

        cout << "Enter your choice: ";
        if (!readInt(choice)) {
            break;
        }

        switch (choice) {
            case 1: {
                if (tableCount == MAX_TABLES) {
                    cout << "Table limit reached.\n";
                    break;
                }
                string name;
                cout << "Table name: ";
                cin >> name;
                if (findTable(tables, tableCount, name) != nullptr) {
                    cout << "A table named " << name << " already exists.\n";
                    break;
                }

                int numColumns{0};
                cout << "Number of columns: ";
                if (!readInt(numColumns) || numColumns < 1) {
                    cout << "A table needs at least one column.\n";
                    break;
                }

                string* columnNames{new string[numColumns]};
                for (int i = 0; i < numColumns; i++) {
                    cout << "Column " << i + 1 << " name: ";
                    cin >> columnNames[i];
                }
                tables[tableCount] = new Table(name, columnNames, numColumns);
                tableCount++;
                delete[] columnNames;
                if (transaction.isActive()) {
                    transaction.recordCreate(tables[tableCount - 1]);
                }
                cout << "Created table " << name << ".\n";
                break;
            }

            case 2: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                string* values{askForRow(table)};
                table->insertRow(values);
                delete[] values;
                if (transaction.isActive()) {
                    transaction.recordInsert(table);
                }
                cout << "Row added.\n";
                break;
            }

            case 3: {
                Table* table{askForTable(tables, tableCount)};
                if (table != nullptr) {
                    table->print();
                }
                break;
            }

            case 4:
                if (tableCount == 0) {
                    cout << "No tables yet.\n";
                }
                for (int i = 0; i < tableCount; i++) {
                    cout << tables[i]->getName() << " (" << tables[i]->getColumnCount()
                         << " columns, " << tables[i]->getRowCount() << " rows)\n";
                }
                break;

            case 5: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                int row{0};
                cout << "Row number: ";
                if (!readInt(row) || row < 0 || row >= table->getRowCount()) {
                    cout << "Invalid row.\n";
                    break;
                }
                string* values{askForRow(table)};
                if (transaction.isActive()) {
                    transaction.recordUpdate(table, row); // Remember the old row first.
                }
                table->updateRow(row, values);
                delete[] values;
                cout << "Row updated.\n";
                break;
            }

            case 6:
                // Saving now would write changes that might still be rolled back.
                if (transaction.isActive()) {
                    cout << "A transaction is open. Commit (9) or roll back (10) first.\n";
                    break;
                }
                saveTables(tables, tableCount);
                break;

            case 7: {
                Table* table{askForTable(tables, tableCount)};
                if (table == nullptr) {
                    break;
                }
                if (table->getRowCount() == 0) {
                    cout << "This table has no rows to delete.\n";
                    break;
                }
                int row{0};
                cout << "Row number to delete: ";
                if (!readInt(row) || row < 0 || row >= table->getRowCount()) {
                    cout << "Invalid row.\n";
                    break;
                }
                if (transaction.isActive()) {
                    transaction.recordDelete(table, row); // Remember the row before it is gone.
                }
                table->deleteRow(row);
                cout << "Row " << row << " deleted. Rows after it moved up one spot.\n";
                break;
            }

            case 8:
                if (transaction.isActive()) {
                    cout << "A transaction is already open.\n";
                    break;
                }
                transaction.begin();
                cout << "Transaction started. Changes can be undone until you commit.\n";
                break;

            case 9:
                if (!transaction.isActive()) {
                    cout << "No transaction is open.\n";
                    break;
                }
                cout << "Committed " << transaction.getChangeCount() << " change(s).\n";
                transaction.commit();
                saveTables(tables, tableCount); // A commit is written to the file right away.
                break;

            case 10:
                if (!transaction.isActive()) {
                    cout << "No transaction is open.\n";
                    break;
                }
                cout << "Rolled back " << transaction.getChangeCount() << " change(s).\n";
                transaction.rollback(tables, tableCount);
                break;

            case 0:
                cout << "Exiting IronDB.\n";
                break;

            default:
                cout << "Invalid choice. Try again.\n";
                break;
        }
    }

    // Changes that were never committed do not count, so undo them before saving.
    if (transaction.isActive()) {
        cout << "Transaction was not committed. Rolling back "
             << transaction.getChangeCount() << " change(s).\n";
        transaction.rollback(tables, tableCount);
    }

    // Save before quitting so nothing is lost.
    saveTables(tables, tableCount);

    for (int i = 0; i < tableCount; i++) {
        delete tables[i];
    }
    return 0;
}
