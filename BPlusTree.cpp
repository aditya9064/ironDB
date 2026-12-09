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

void BPlusTree::insert(const string& key, int row) {
    nodesVisited = 0;
    if (root == nullptr) {
        root = new BPlusNode(true);
    }
    string upKey;
    int upRow{-1};
    BPlusNode* newNode{nullptr};
    if (insertInto(root, key, row, upKey, upRow, newNode)) {
        // The root split, so the tree gets one level taller. This is the only
        // way a B+ tree grows down, which is why every leaf stays at the same
        // depth no matter what order the values came in.
        BPlusNode* newRoot{new BPlusNode(false)};
        newRoot->keys[0] = upKey;
        newRoot->rows[0] = upRow;
        newRoot->keyCount = 1;
        newRoot->children[0] = root;
        newRoot->children[1] = newNode;
        root = newRoot;
    }
    entryCount++;
}

// Puts one entry in the subtree under node. Returns true when node had to be
// split, and then upKey, upRow and newNode describe the key that has to move
// up into the parent and the new half that goes with it.
bool BPlusTree::insertInto(BPlusNode* node, const string& key, int row,
                           string& upKey, int& upRow, BPlusNode*& newNode) {
    nodesVisited++;
    if (node->isLeaf) {
        // Slide every later entry up one spot so the keys stay sorted. The
        // spare slot is what lets the leaf hold one key too many for a moment.
        int at{node->keyCount};
        while (at > 0 && compareEntries(key, row, node->keys[at - 1], node->rows[at - 1]) < 0) {
            node->keys[at] = node->keys[at - 1];
            node->rows[at] = node->rows[at - 1];
            at--;
        }
        node->keys[at] = key;
        node->rows[at] = row;
        node->keyCount++;
        if (node->keyCount > MAX_KEYS) {
            splitLeaf(node, upKey, upRow, newNode);
            return true;
        }
        return false;
    }

    // Go down the first child whose signpost is already past (key, row).
    int child{node->keyCount};
    for (int i = 0; i < node->keyCount; i++) {
        if (compareEntries(key, row, node->keys[i], node->rows[i]) < 0) {
            child = i;
            break;
        }
    }
    string childKey;
    int childRow{-1};
    BPlusNode* childNode{nullptr};
    if (!insertInto(node->children[child], key, row, childKey, childRow, childNode)) {
        return false;
    }

    // The child split. Its pushed up key becomes a new signpost here, and the
    // new half becomes the child just to the right of it. Note the children
    // move from i + 1, because child i stays where it is.
    for (int i = node->keyCount; i > child; i--) {
        node->keys[i] = node->keys[i - 1];
        node->rows[i] = node->rows[i - 1];
        node->children[i + 1] = node->children[i];
    }
    node->keys[child] = childKey;
    node->rows[child] = childRow;
    node->children[child + 1] = childNode;
    node->keyCount++;
    if (node->keyCount > MAX_KEYS) {
        splitInternal(node, upKey, upRow, newNode);
        return true;
    }
    return false;
}

// Splits a full leaf into two. The first key of the new right leaf is COPIED
// up to the parent, because the leaf still holds the real entry.
void BPlusTree::splitLeaf(BPlusNode* leaf, string& upKey, int& upRow, BPlusNode*& newNode) {
    int leftCount{(leaf->keyCount + 1) / 2};
    BPlusNode* right{new BPlusNode(true)};
    for (int i = leftCount; i < leaf->keyCount; i++) {
        right->keys[i - leftCount] = leaf->keys[i];
        right->rows[i - leftCount] = leaf->rows[i];
        leaf->keys[i] = "";
        leaf->rows[i] = -1;
    }
    right->keyCount = leaf->keyCount - leftCount;
    leaf->keyCount = leftCount;
    // The new leaf goes into the chain right after the old one, so the leaves
    // stay in sorted order from left to right.
    right->next = leaf->next;
    leaf->next = right;
    upKey = right->keys[0];
    upRow = right->rows[0];
    newNode = right;
}

// Splits a full internal node. Here the middle key MOVES up instead of being
// copied: an internal key is only a signpost, and the parent becomes the
// signpost for the two halves.
void BPlusTree::splitInternal(BPlusNode* node, string& upKey, int& upRow, BPlusNode*& newNode) {
    int middle{node->keyCount / 2};
    upKey = node->keys[middle];
    upRow = node->rows[middle];
    BPlusNode* right{new BPlusNode(false)};
    for (int i = middle + 1; i < node->keyCount; i++) {
        right->keys[i - middle - 1] = node->keys[i];
        right->rows[i - middle - 1] = node->rows[i];
        node->keys[i] = "";
        node->rows[i] = -1;
    }
    // A node with n keys has n + 1 children, so the children run one past the keys.
    for (int i = middle + 1; i <= node->keyCount; i++) {
        right->children[i - middle - 1] = node->children[i];
        node->children[i] = nullptr;
    }
    right->keyCount = node->keyCount - middle - 1;
    node->keys[middle] = "";
    node->rows[middle] = -1;
    node->keyCount = middle;
    newNode = right;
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

// A range search starts the same way as an equals search and then just keeps
// walking the chain of leaves. That is the whole reason the leaves are linked:
// no going back up to the parent between leaves.
int BPlusTree::findRange(const string& low, const string& high, int* outRows, int maxOut) {
    nodesVisited = 0;
    if (root == nullptr || compareKeys(low, high) > 0) {
        return 0;
    }
    BPlusNode* leaf{findLeaf(low, -1)};
    int found{0};
    while (leaf != nullptr) {
        for (int i = 0; i < leaf->keyCount; i++) {
            if (compareKeys(leaf->keys[i], low) < 0) {
                continue; // Still before the start of the range.
            }
            if (compareKeys(leaf->keys[i], high) > 0) {
                return found; // Past the end, and the rest is even bigger.
            }
            if (found < maxOut) {
                outRows[found] = leaf->rows[i];
                found++;
            }
        }
        leaf = leaf->next;
        if (leaf != nullptr) {
            nodesVisited++;
        }
    }
    return found;
}

// Counts every node in a subtree, so print can make an array big enough to
// hold one level of the tree.
int BPlusTree::countNodes(BPlusNode* node) const {
    if (node == nullptr) {
        return 0;
    }
    int total{1};
    if (!node->isLeaf) {
        for (int i = 0; i <= node->keyCount; i++) {
            total += countNodes(node->children[i]);
        }
    }
    return total;
}

// Prints the tree one level at a time, so the shape of it is easy to see.
// It keeps the nodes of the level it is printing in one array and fills a
// second array with their children, then swaps them over.
void BPlusTree::print() const {
    cout << "Index on " << tableName << "." << columnName
         << " (" << entryCount << " entries, up to " << MAX_KEYS << " keys per node)\n";
    if (root == nullptr) {
        cout << "(the index is empty)\n";
        return;
    }
    int total{countNodes(root)};
    BPlusNode** level{new BPlusNode*[total]};
    BPlusNode** nextLevel{new BPlusNode*[total]};
    level[0] = root;
    int levelCount{1};
    int depth{0};
    while (levelCount > 0) {
        cout << "Level " << depth << ":";
        int nextCount{0};
        for (int i = 0; i < levelCount; i++) {
            cout << " [";
            for (int k = 0; k < level[i]->keyCount; k++) {
                if (k > 0) {
                    cout << " ";
                }
                cout << level[i]->keys[k];
            }
            cout << "]";
            if (!level[i]->isLeaf) {
                for (int c = 0; c <= level[i]->keyCount; c++) {
                    nextLevel[nextCount] = level[i]->children[c];
                    nextCount++;
                }
            }
        }
        cout << "\n";
        for (int i = 0; i < nextCount; i++) {
            level[i] = nextLevel[i];
        }
        levelCount = nextCount;
        depth++;
    }
    delete[] level;
    delete[] nextLevel;
}

// Walks down the left edge to the first entry of a subtree.
void BPlusTree::smallestEntry(BPlusNode* node, string& key, int& row) const {
    while (!node->isLeaf) {
        node = node->children[0];
    }
    key = node->keys[0];
    row = node->rows[0];
}

// Walks down the right edge to the last entry of a subtree.
void BPlusTree::largestEntry(BPlusNode* node, string& key, int& row) const {
    while (!node->isLeaf) {
        node = node->children[node->keyCount];
    }
    key = node->keys[node->keyCount - 1];
    row = node->rows[node->keyCount - 1];
}

// Checks one node and everything under it. leafDepth starts at -1 and is set
// by the first leaf that is reached, so every later leaf can be compared
// against it. entries adds up how many entries the leaves hold.
bool BPlusTree::checkNode(BPlusNode* node, int depth, int& leafDepth, int& entries, bool isRoot) const {
    if (node->keyCount > MAX_KEYS) {
        cout << "validate: a node has " << node->keyCount << " keys, more than " << MAX_KEYS << ".\n";
        return false;
    }
    if (isRoot && node->keyCount < 1) {
        cout << "validate: the root has no keys.\n";
        return false;
    }
    // Every node except the root has to be at least half full. This is what
    // keeps the tree short instead of a long thin chain of nearly empty nodes.
    if (!isRoot && node->keyCount < MAX_KEYS / 2) {
        cout << "validate: a node has only " << node->keyCount << " keys, fewer than "
             << MAX_KEYS / 2 << ".\n";
        return false;
    }
    for (int i = 1; i < node->keyCount; i++) {
        if (compareEntries(node->keys[i - 1], node->rows[i - 1], node->keys[i], node->rows[i]) >= 0) {
            cout << "validate: the keys in a node are not sorted (" << node->keys[i - 1]
                 << " then " << node->keys[i] << ").\n";
            return false;
        }
    }

    if (node->isLeaf) {
        if (leafDepth == -1) {
            leafDepth = depth;
        } else if (depth != leafDepth) {
            cout << "validate: a leaf is at depth " << depth << " but another is at "
                 << leafDepth << ".\n";
            return false;
        }
        entries += node->keyCount;
        return true;
    }

    for (int i = 0; i <= node->keyCount; i++) {
        if (node->children[i] == nullptr) {
            cout << "validate: an internal node is missing child " << i << ".\n";
            return false;
        }
    }
    // Each signpost has to really divide its two children, or the walk down
    // would end up in the wrong leaf.
    for (int i = 0; i < node->keyCount; i++) {
        string edgeKey;
        int edgeRow{-1};
        largestEntry(node->children[i], edgeKey, edgeRow);
        if (compareEntries(edgeKey, edgeRow, node->keys[i], node->rows[i]) >= 0) {
            cout << "validate: the signpost " << node->keys[i] << " is not above everything to its left.\n";
            return false;
        }
        smallestEntry(node->children[i + 1], edgeKey, edgeRow);
        if (compareEntries(edgeKey, edgeRow, node->keys[i], node->rows[i]) < 0) {
            cout << "validate: the signpost " << node->keys[i] << " is not below everything to its right.\n";
            return false;
        }
    }
    for (int i = 0; i <= node->keyCount; i++) {
        if (!checkNode(node->children[i], depth + 1, leafDepth, entries, false)) {
            return false;
        }
    }
    return true;
}

// Checks every rule the tree is supposed to follow. This is the test that is
// run after the other tests, because a tree can give a right answer today and
// still be built wrong.
bool BPlusTree::validate() const {
    if (root == nullptr) {
        return entryCount == 0;
    }
    int leafDepth{-1};
    int entries{0};
    if (!checkNode(root, 0, leafDepth, entries, true)) {
        return false;
    }
    if (entries != entryCount) {
        cout << "validate: the leaves hold " << entries << " entries but the tree counted "
             << entryCount << ".\n";
        return false;
    }
    // Now the same check along the chain of leaves. Walking it has to give
    // every entry exactly once, in sorted order.
    BPlusNode* leaf{root};
    while (!leaf->isLeaf) {
        leaf = leaf->children[0];
    }
    int walked{0};
    string lastKey;
    int lastRow{-1};
    bool first{true};
    while (leaf != nullptr) {
        for (int i = 0; i < leaf->keyCount; i++) {
            if (!first && compareEntries(lastKey, lastRow, leaf->keys[i], leaf->rows[i]) >= 0) {
                cout << "validate: the leaf chain is not sorted (" << lastKey << " then "
                     << leaf->keys[i] << ").\n";
                return false;
            }
            lastKey = leaf->keys[i];
            lastRow = leaf->rows[i];
            first = false;
            walked++;
        }
        leaf = leaf->next;
    }
    if (walked != entryCount) {
        cout << "validate: the leaf chain has " << walked << " entries but the tree counted "
             << entryCount << ".\n";
        return false;
    }
    return true;
}
