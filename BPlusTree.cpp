/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Koushik Cherukuri
Last Modified: 2026-12-08
**/

#include "BPlusTree.h"
#include <iostream>
using namespace std;

// True when the whole value is a plain number, like "12", "-3" or "3.5".
// stod is not used for this test because it happily accepts "12abc".
bool isNumber(const string& value) {
    if (value.length() == 0) {
        return false;
    }
    int i{0};
    if (value[0] == '+' || value[0] == '-') {
        i = 1;
    }
    int digits{0};
    int dots{0};
    while (i < static_cast<int>(value.length())) {
        char c{value[i]};
        if (c >= '0' && c <= '9') {
            digits++;
        } else if (c == '.') {
            dots++;
        } else {
            return false;
        }
        i++;
    }
    return digits > 0 && dots <= 1;
}

int compareKeys(const string& a, const string& b) {
    bool aIsNumber{isNumber(a)};
    bool bIsNumber{isNumber(b)};
    if (aIsNumber && bIsNumber) {
        double x{stod(a)};
        double y{stod(b)};
        if (x < y) {
            return -1;
        }
        if (x > y) {
            return 1;
        }
        return 0;
    }
    // One is a number and the other is not. Numbers are put before words on
    // purpose. Comparing them as text instead would give an order that
    // contradicts itself (NOTES.md explains why).
    if (aIsNumber) {
        return -1;
    }
    if (bIsNumber) {
        return 1;
    }
    if (a < b) {
        return -1;
    }
    if (a > b) {
        return 1;
    }
    return 0;
}

// A column like gpa has the same value in many rows, so the value on its own
// is not unique. The tree is ordered by the value first and the row number
// second, which makes every entry different from every other one.
int compareEntries(const string& keyA, int rowA, const string& keyB, int rowB) {
    int byKey{compareKeys(keyA, keyB)};
    if (byKey != 0) {
        return byKey;
    }
    if (rowA < rowB) {
        return -1;
    }
    if (rowA > rowB) {
        return 1;
    }
    return 0;
}

BPlusNode::BPlusNode(bool leaf) {
    isLeaf = leaf;
    keys = new string[MAX_KEYS + 1];
    rows = new int[MAX_KEYS + 1];
    for (int i = 0; i < MAX_KEYS + 1; i++) {
        rows[i] = -1;
    }
    if (!isLeaf) {
        children = new BPlusNode*[MAX_KEYS + 2]{};
    }
}

// Only the arrays are freed here. The child nodes belong to the tree, which
// deletes them from the bottom up in deleteNodes.
BPlusNode::~BPlusNode() {
    delete[] keys;
    delete[] rows;
    delete[] children;
}

BPlusTree::BPlusTree(const string& table, const string& column) {
    tableName = table;
    columnName = column;
}

BPlusTree::~BPlusTree() {
    deleteNodes(root);
    root = nullptr;
}

// Deletes a whole subtree. The children go first, because a node cannot be
// asked for its children after it is gone.
void BPlusTree::deleteNodes(BPlusNode* node) {
    if (node == nullptr) {
        return;
    }
    if (!node->isLeaf) {
        for (int i = 0; i <= node->keyCount; i++) {
            deleteNodes(node->children[i]);
        }
    }
    delete node;
}

string BPlusTree::getTableName() const {
    return tableName;
}

string BPlusTree::getColumnName() const {
    return columnName;
}

int BPlusTree::getEntryCount() const {
    return entryCount;
}

int BPlusTree::getNodesVisited() const {
    return nodesVisited;
}

BPlusNode* BPlusTree::findLeaf(const string& key, int row) {
    BPlusNode* node{root};
    while (node != nullptr && !node->isLeaf) {
        nodesVisited++;
        // Go down the first child whose signpost is already past (key, row).
        // A node with n keys has n + 1 children, so falling off the end of the
        // keys means the last child.
        int child{node->keyCount};
        for (int i = 0; i < node->keyCount; i++) {
            if (compareEntries(key, row, node->keys[i], node->rows[i]) < 0) {
                child = i;
                break;
            }
        }
        node = node->children[child];
    }
    if (node != nullptr) {
        nodesVisited++;
    }
    return node;
}

bool BPlusTree::insert(const string& key, int row) {
    if (root == nullptr) {
        root = new BPlusNode(true);
    }
    nodesVisited = 0;
    BPlusNode* leaf{findLeaf(key, row)};
    // Splitting is not written yet, so a full leaf has to say no for now.
    if (leaf->keyCount >= MAX_KEYS) {
        return false;
    }
    // Make room by sliding every later entry up one spot, so the keys in the
    // leaf stay sorted.
    int at{leaf->keyCount};
    while (at > 0 && compareEntries(key, row, leaf->keys[at - 1], leaf->rows[at - 1]) < 0) {
        leaf->keys[at] = leaf->keys[at - 1];
        leaf->rows[at] = leaf->rows[at - 1];
        at--;
    }
    leaf->keys[at] = key;
    leaf->rows[at] = row;
    leaf->keyCount++;
    entryCount++;
    return true;
}

int BPlusTree::findEqual(const string& key, int* outRows, int maxOut) {
    nodesVisited = 0;
    if (root == nullptr) {
        return 0;
    }
    // Row -1 is lower than any real row number, so the walk down lands on the
    // leftmost leaf that could hold this value, even when it is in many rows.
    BPlusNode* leaf{findLeaf(key, -1)};
    int found{0};
    while (leaf != nullptr) {
        for (int i = 0; i < leaf->keyCount; i++) {
            int compared{compareKeys(leaf->keys[i], key)};
            if (compared < 0) {
                continue; // Still before the value we want.
            }
            if (compared > 0) {
                return found; // The leaves are sorted, so there are no more.
            }
            if (found < maxOut) {
                outRows[found] = leaf->rows[i];
                found++;
            }
        }
        // Equal values can run over into the next leaf, so follow the link.
        leaf = leaf->next;
        if (leaf != nullptr) {
            nodesVisited++;
        }
    }
    return found;
}
