/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Liam Salas
Last Modified: 2026-12-06
**/

#ifndef TRANSACTION_H
#define TRANSACTION_H

#include <string>
#include "Table.h"

// The kinds of changes a transaction can undo.
enum ChangeType { CREATE_TABLE, INSERT_ROW, UPDATE_ROW, DELETE_ROW };

// One entry in the undo log. It remembers enough to put things back.
struct Change {
    ChangeType type;
    Table* table;           // The table that changed (owned by main, not by the change).
    int row;                // The row that changed.
    std::string* oldValues; // The row before an update or delete (nullptr otherwise).
};

class Transaction {
public:
    Transaction();
    ~Transaction();
    // Copying is turned off so two transactions never delete the same arrays.
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void begin();
    bool isActive() const;
    int getChangeCount() const;

    // Call these right before (update, delete) or right after (create, insert) a change.
    void recordCreate(Table* table);
    void recordInsert(Table* table);
    void recordUpdate(Table* table, int row);
    void recordDelete(Table* table, int row);

    void commit();
    void rollback(Table* tables[], int& tableCount);

private:
    bool active{false};
    Change* changes{nullptr};
    int count{0};
    int capacity{0};
    void addChange(ChangeType type, Table* table, int row, std::string* oldValues);
    void grow();
    void clear();
};

#endif
