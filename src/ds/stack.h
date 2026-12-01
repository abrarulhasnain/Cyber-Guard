#pragma once
#include <cstdio>

// Stack<T> - LIFO stack implemented with a singly linked list (top pointer).
// No STL containers. push/pop/top are O(1).

template<typename T>
struct StackNode {
    T data;        // value stored in this node
    StackNode* next; // pointer to the node below this one
};

template<typename T>
class Stack {
private:
    StackNode<T>* topPtr; // top node of the stack
    int count;            // number of items currently in the stack

public:
    // Creates an empty stack. Time: O(1).
    Stack() : topPtr(nullptr), count(0) {}

    // Frees every node so there are no memory leaks. Time: O(n).
    ~Stack() {
        while (!isEmpty()) {
            pop();
        }
    }

    // Copying is disabled to avoid shallow-copy bugs (student-level rule).
    Stack(const Stack<T>&) = delete;
    Stack<T>& operator=(const Stack<T>&) = delete;

    // Pushes value onto the top of the stack. Time: O(1).
    void push(const T& value) {
        StackNode<T>* node = new StackNode<T>();
        node->data = value;
        node->next = topPtr;
        topPtr = node;
        count++;
    }

    // Removes and returns the top value. If empty, prints a warning and returns T() (never crashes). Time: O(1).
    T pop() {
        if (isEmpty()) {
            printf("Stack::pop warning: stack is empty\n");
            return T();
        }
        StackNode<T>* temp = topPtr;
        T value = topPtr->data;
        topPtr = topPtr->next;
        delete temp;
        count--;
        return value;
    }

    // Returns a reference to the top value without removing it. Do not call on an empty stack. Time: O(1).
    const T& top() const {
        return topPtr->data;
    }

    // Returns true if the stack has no items. Time: O(1).
    bool isEmpty() const {
        return count == 0;
    }

    // Returns the number of items in the stack. Time: O(1).
    int size() const {
        return count;
    }
};
