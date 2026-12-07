/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas
Last Modified: 2026-12-06
**/

#include "Transaction.h"
using namespace std;

Transaction::Transaction() {}

Transaction::~Transaction() {
    clear();
    delete[] changes;
}

void Transaction::begin() {
    clear();
    active = true;
}

bool Transaction::isActive() const {
    return active;
}

int Transaction::getChangeCount() const {
    return count;
}

void Transaction::recordCreate(Table* table) {
    addChange(CREATE_TABLE, table, 0, nullptr);
}

// The new row is always added at the end, so it is the last row.
void Transaction::recordInsert(Table* table) {
    addChange(INSERT_ROW, table, table->getRowCount() - 1, nullptr);
}

// Save a copy of the row before it gets changed.
void Transaction::recordUpdate(Table* table, int row) {
    addChange(UPDATE_ROW, table, row, table->copyRow(row));
}

// Save a copy of the row before it gets deleted.
void Transaction::recordDelete(Table* table, int row) {
    addChange(DELETE_ROW, table, row, table->copyRow(row));
}

// Keep every change and forget the undo log.
void Transaction::commit() {
    clear();
    active = false;
}

// Undo every change, newest first. Going backwards matters: each undo puts
// the data back exactly how it was right before that change happened.
void Transaction::rollback(Table* tables[], int& tableCount) {
    for (int i = count - 1; i >= 0; i--) {
        Change& change{changes[i]};
        switch (change.type) {
            case CREATE_TABLE:
                // Tables are only ever added at the end, so the new one is last.
                if (tableCount > 0 && tables[tableCount - 1] == change.table) {
                    delete tables[tableCount - 1];
                    tables[tableCount - 1] = nullptr;
                    tableCount--;
                }
                break;
            case INSERT_ROW:
                change.table->deleteRow(change.row);
                break;
            case UPDATE_ROW:
                change.table->updateRow(change.row, change.oldValues);
                break;
            case DELETE_ROW:
                change.table->insertRowAt(change.row, change.oldValues);
                break;
        }
    }
    clear();
    active = false;
}

void Transaction::addChange(ChangeType type, Table* table, int row, string* oldValues) {
    if (count == capacity) {
        grow();
    }
    changes[count].type = type;
    changes[count].table = table;
    changes[count].row = row;
    changes[count].oldValues = oldValues;
    count++;
}

// Same idea as Column::grow: make a bigger array and copy the changes over.
void Transaction::grow() {
    int newCapacity{capacity == 0 ? 4 : capacity * 2};
    Change* newChanges{new Change[newCapacity]};
    for (int i = 0; i < count; i++) {
        newChanges[i] = changes[i];
    }
    delete[] changes;
    changes = newChanges;
    capacity = newCapacity;
}

// Free the saved rows and empty the log (the array itself is kept for reuse).
void Transaction::clear() {
    for (int i = 0; i < count; i++) {
        delete[] changes[i].oldValues;
        changes[i].oldValues = nullptr;
    }
    count = 0;
}
