#pragma once
#include <cstdio>

// Queue<T> - FIFO queue implemented with a singly linked list (head + tail).
// No STL containers. enqueue/dequeue are O(1).

template<typename T>
struct QueueNode {
    T data;         // value stored in this node
    QueueNode* next; // pointer to the next node in the queue
};

template<typename T>
class Queue {
private:
    QueueNode<T>* head; // front of the queue (dequeue happens here)
    QueueNode<T>* tail; // back of the queue (enqueue happens here)
    int count;          // number of items currently in the queue

public:
    // Creates an empty queue. Time: O(1).
    Queue() : head(nullptr), tail(nullptr), count(0) {}

    // Frees every node so there are no memory leaks. Time: O(n).
    ~Queue() {
        while (!isEmpty()) {
            dequeue();
        }
    }

    // Copying is disabled to avoid shallow-copy bugs (student-level rule).
    Queue(const Queue<T>&) = delete;
    Queue<T>& operator=(const Queue<T>&) = delete;

    // Adds value at the back of the queue. Time: O(1).
    void enqueue(const T& value) {
        QueueNode<T>* node = new QueueNode<T>();
        node->data = value;
        node->next = nullptr;
        if (tail == nullptr) {
            head = node;
            tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
        count++;
    }

    // Removes and returns the front value. If empty, prints a warning and returns T() (never crashes). Time: O(1).
    T dequeue() {
        if (isEmpty()) {
            printf("Queue::dequeue warning: queue is empty\n");
            return T();
        }
        QueueNode<T>* temp = head;
        T value = head->data;
        head = head->next;
        if (head == nullptr) {
            tail = nullptr;
        }
        delete temp;
        count--;
        return value;
    }

    // Returns true if the queue has no items. Time: O(1).
    bool isEmpty() const {
        return count == 0;
    }

    // Returns the number of items in the queue. Time: O(1).
    int size() const {
        return count;
    }
};
