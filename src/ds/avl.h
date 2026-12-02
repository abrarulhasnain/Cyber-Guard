// avl.h - AVL Tree (self-balancing BST) that maps a long long key to a value.
// Owner: M2
#pragma once

template<typename V>
class AVLTree {
private:
    struct Node {
        long long key;
        V value;
        Node* left;
        Node* right;
        int height;          // height of the subtree rooted here (leaf = 1)
    };
    Node* root;
    int   count;

    AVLTree(const AVLTree&) = delete;
    AVLTree& operator=(const AVLTree&) = delete;

    // Deletes all nodes (post-order). Time: O(n)
    void destroy(Node* n) {
        if (n == nullptr) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    // Height of a node (null = 0). Time: O(1)
    int h(const Node* n) const { return (n == nullptr) ? 0 : n->height; }

    // Recalculate n->height from its children. Time: O(1)
    void updateHeight(Node* n) {
        int l = h(n->left);
        int r = h(n->right);
        n->height = 1 + (l > r ? l : r);
    }

    // Balance factor = left height - right height. Time: O(1)
    int balanceOf(const Node* n) const {
        if (n == nullptr) return 0;
        return h(n->left) - h(n->right);
    }

    // Right rotation around y. Returns the new top node. Time: O(1)
    //       y              x
    //      / \            / \
    //     x   C   --->   A   y
    //    / \                / \
    //   A   B              B   C
    Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* B = x->right;
        x->right = y;
        y->left = B;
        updateHeight(y);       // y is lower now, so update it first
        updateHeight(x);
        return x;
    }

    // Left rotation around x (mirror of rotateRight). Time: O(1)
    Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* B = y->left;
        y->left = x;
        x->right = B;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    // Fixes the balance at n if needed (4 cases: LL, LR, RR, RL).
    // Returns the new top node of this subtree. Time: O(1)
    Node* rebalance(Node* n) {
        updateHeight(n);
        int bf = balanceOf(n);
        if (bf > 1) {                                  // left side too heavy
            if (balanceOf(n->left) < 0)                // LR case
                n->left = rotateLeft(n->left);
            return rotateRight(n);                     // LL case
        }
        if (bf < -1) {                                 // right side too heavy
            if (balanceOf(n->right) > 0)               // RL case
                n->right = rotateRight(n->right);
            return rotateLeft(n);                      // RR case
        }
        return n;                                      // already balanced
    }

    // Recursive insert. Sets inserted=false if key already exists.
    // Time: O(log n)
    Node* insertNode(Node* n, long long key, const V& value, bool& inserted) {
        if (n == nullptr) {                            // found the empty spot
            Node* fresh = new Node;
            fresh->key = key;
            fresh->value = value;
            fresh->left = nullptr;
            fresh->right = nullptr;
            fresh->height = 1;
            inserted = true;
            return fresh;
        }
        if (key < n->key)
            n->left = insertNode(n->left, key, value, inserted);
        else if (key > n->key)
            n->right = insertNode(n->right, key, value, inserted);
        else {
            inserted = false;                          // duplicate key
            return n;
        }
        return rebalance(n);                           // fix balance on the way back up
    }

    // In-order walk that only visits keys inside [lo, hi]. Skips useless subtrees.
    // Time: O(log n + k) where k = number of results
    void rangeHelper(const Node* n, long long lo, long long hi,
                     V out[], int maxOut, int& found) const {
        if (n == nullptr) return;
        if (lo < n->key)                               // left side may have keys >= lo
            rangeHelper(n->left, lo, hi, out, maxOut, found);
        if (n->key >= lo && n->key <= hi && found < maxOut) {
            out[found] = n->value;
            found++;
        }
        if (hi > n->key)                               // right side may have keys <= hi
            rangeHelper(n->right, lo, hi, out, maxOut, found);
    }

public:
    AVLTree() : root(nullptr), count(0) {}
    ~AVLTree() { destroy(root); }

    // Insert key/value. Returns false (and changes nothing) if key exists.
    // Time: O(log n)
    bool insert(long long key, const V& value) {
        bool inserted = false;
        root = insertNode(root, key, value, inserted);
        if (inserted) count++;
        return inserted;
    }

    // Returns pointer to the stored value, or nullptr if key is missing.
    // The pointer lets the caller modify the value in place. Time: O(log n)
    V* find(long long key) {
        Node* cur = root;
        while (cur != nullptr) {
            if (key == cur->key) return &(cur->value);
            if (key < cur->key) cur = cur->left;
            else                cur = cur->right;
        }
        return nullptr;
    }

    // Number of stored keys. Time: O(1)
    int size() const { return count; }

    // Height of the tree (0 if empty). Time: O(1)
    int height() const { return h(root); }

    // Copies values whose key is in [lo, hi] into out[] in sorted key order.
    // Stops at maxOut items. Returns how many were copied. Time: O(log n + k)
    int rangeQuery(long long lo, long long hi, V out[], int maxOut) const {
        int found = 0;
        rangeHelper(root, lo, hi, out, maxOut, found);
        return found;
    }
};