// bst.h - Binary Search Tree of long long keys (used for the blacklist).
// Owner: M2
#pragma once

class BST {
private:
    struct Node {
        long long key;
        Node* left;
        Node* right;
    };
    Node* root;
    int   count;

    // Deletes every node below n (post-order). Time: O(n)
    void destroy(Node* n) {
        if (n == nullptr) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    // Height of the subtree at n (empty tree = 0). Time: O(n)
    int heightOf(const Node* n) const {
        if (n == nullptr) return 0;
        int l = heightOf(n->left);
        int r = heightOf(n->right);
        return 1 + (l > r ? l : r);
    }

    // Copying a tree is not allowed (would cause double delete)
    BST(const BST&) = delete;
    BST& operator=(const BST&) = delete;

public:
    BST() : root(nullptr), count(0) {}
    ~BST() { destroy(root); }

    // Adds key. Returns false if the key already exists.
    // Time: O(h) -> O(log n) average, O(n) worst case (sorted input)
    bool insert(long long key) {
        Node* parent = nullptr;
        Node* cur = root;
        while (cur != nullptr) {
            if (key == cur->key) return false;      // duplicate
            parent = cur;
            if (key < cur->key) cur = cur->left;
            else                cur = cur->right;
        }
        Node* n = new Node;
        n->key = key;
        n->left = nullptr;
        n->right = nullptr;
        if (parent == nullptr)       root = n;      // tree was empty
        else if (key < parent->key)  parent->left = n;
        else                         parent->right = n;
        count++;
        return true;
    }

    // Returns true if key is in the tree. Time: O(h)
    bool contains(long long key) const {
        const Node* cur = root;
        while (cur != nullptr) {
            if (key == cur->key) return true;
            if (key < cur->key) cur = cur->left;
            else                cur = cur->right;
        }
        return false;
    }

    // Number of keys stored. Time: O(1)
    int size() const { return count; }

    // Height of the tree (0 if empty). Time: O(n)
    int height() const { return heightOf(root); }
};