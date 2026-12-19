// linkedlist.h - Simple singly linked list (used by Graph for adjacency lists).
// Owner: M3
#pragma once

template<typename T>
class LinkedList {
public:
    struct Node {
        T data;
        Node* next;
    };

private:
    Node* first;     // first node (nullptr if list is empty)
    Node* last;      // last node, so pushBack does not need to walk the list
    int   count;

    // Copying is not allowed (two lists would delete the same nodes)
    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

public:
    LinkedList() : first(nullptr), last(nullptr), count(0) {}

    // Deletes every node. Time: O(n)
    ~LinkedList() {
        Node* cur = first;
        while (cur != nullptr) {
            Node* nextNode = cur->next;
            delete cur;
            cur = nextNode;
        }
    }

    // Adds v at the end of the list. Time: O(1)
    void pushBack(const T& v) {
        Node* n = new Node;
        n->data = v;
        n->next = nullptr;
        if (last == nullptr) first = n;     // list was empty
        else                 last->next = n;
        last = n;
        count++;
    }

    // Number of items. Time: O(1)
    int size() const { return count; }

    // First node, to start walking the list: for (p = l.head(); p; p = p->next)
    // Time: O(1)
    const Node* head() const { return first; }
};