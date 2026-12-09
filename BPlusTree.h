/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Koushik Cherukuri
Last Modified: 2026-12-08
**/

#ifndef BPLUSTREE_H
#define BPLUSTREE_H

#include <string>

// A B+ tree is an index: a sorted map from a value in one column to the row
// number where that value is. Without one, a search has to look at every row.
// With one, it walks down from the root and only looks at a few nodes.
//
// The tree has two kinds of node. Leaves hold the real entries (a value and a
// row number) and are linked left to right. Internal nodes hold only signpost
// values that say which child to go down. Every leaf is at the same depth.

// The most keys one node may hold. A small number is used on purpose so nodes
// fill up and split often, which makes the tree easy to check by hand.
const int MAX_KEYS{4};

// Compares two column values the way the index orders them. Returns -1, 0 or 1.
// Two values that both look like numbers are compared as numbers, so 9 comes
// before 10. Anything else is compared as text, and every number is put before
// every word, so the order can never contradict itself (see NOTES.md).
int compareKeys(const std::string& a, const std::string& b);

class BPlusNode {
public:
    explicit BPlusNode(bool leaf);
    ~BPlusNode();
    // Copying is turned off so two nodes never delete the same arrays.
    BPlusNode(const BPlusNode&) = delete;
    BPlusNode& operator=(const BPlusNode&) = delete;

    bool isLeaf{false};
    int keyCount{0};
    // The arrays have one spare slot, so a node can hold one key too many for
    // a moment. That makes splitting easier: insert first, then split.
    std::string* keys{nullptr};     // size MAX_KEYS + 1
    int* rows{nullptr};             // size MAX_KEYS + 1
    BPlusNode** children{nullptr};  // internal nodes only, size MAX_KEYS + 2
    BPlusNode* next{nullptr};       // leaves only: the leaf to the right
};

class BPlusTree {
public:
    BPlusTree(const std::string& table, const std::string& column);
    ~BPlusTree();
    // The tree owns every node, so copying it is turned off like Table and Column.
    BPlusTree(const BPlusTree&) = delete;
    BPlusTree& operator=(const BPlusTree&) = delete;

    std::string getTableName() const;
    std::string getColumnName() const;
    int getEntryCount() const;
    // How many nodes the last search had to look at. This is what makes the
    // index worth having, so it is shown to the user.
    int getNodesVisited() const;

    // Adds one entry. A full node is split in two on the way back up.
    void insert(const std::string& key, int row);

    // Puts the row numbers whose value equals key into outRows, in order, and
    // returns how many there were. Stops at maxOut.
    int findEqual(const std::string& key, int* outRows, int maxOut);

    // Same thing for every value from low to high, both ends included.
    int findRange(const std::string& low, const std::string& high, int* outRows, int maxOut);

    // Prints the tree one level at a time.
    void print() const;

    // Checks every rule a B+ tree has to follow and says what is wrong if
    // something is. Used after every test.
    bool validate() const;

private:
    BPlusNode* root{nullptr};
    std::string tableName;
    std::string columnName;
    int entryCount{0};
    int nodesVisited{0};

    void deleteNodes(BPlusNode* node);
    // Walks from the root down to the leaf where (key, row) belongs. Counts
    // every node it passes through in nodesVisited.
    BPlusNode* findLeaf(const std::string& key, int row);
    bool insertInto(BPlusNode* node, const std::string& key, int row,
                    std::string& upKey, int& upRow, BPlusNode*& newNode);
    void splitLeaf(BPlusNode* leaf, std::string& upKey, int& upRow, BPlusNode*& newNode);
    void splitInternal(BPlusNode* node, std::string& upKey, int& upRow, BPlusNode*& newNode);
    int countNodes(BPlusNode* node) const;
    void smallestEntry(BPlusNode* node, std::string& key, int& row) const;
    void largestEntry(BPlusNode* node, std::string& key, int& row) const;
    bool checkNode(BPlusNode* node, int depth, int& leafDepth, int& entries, bool isRoot) const;
};

#endif
