#pragma once
#include <cstdio>

// MinHeap<T> - array-based binary min-heap ordered by operator<.
// 0-based indexing: parent of i is (i-1)/2, children are 2*i+1 and 2*i+2.
// insert/extractMin are O(log n). Fixed capacity chosen at construction.

template<typename T>
class MinHeap {
private:
    T* arr;       // heap array
    int capacity; // maximum number of items
    int count;    // current number of items

    // Moves the item at index i up while it is smaller than its parent.
    // parent of i is (i-1)/2. Time: O(log n).
    void siftUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!(arr[i] < arr[parent])) break;
            T temp = arr[i];
            arr[i] = arr[parent];
            arr[parent] = temp;
            i = parent;
        }
    }

    // Moves the item at index i down while it is larger than a child.
    // children of i are 2*i+1 and 2*i+2. Time: O(log n).
    void siftDown(int i) {
        while (true) {
            int left = 2 * i + 1;
            int right = 2 * i + 2;
            int smallest = i;
            if (left < count && arr[left] < arr[smallest]) smallest = left;
            if (right < count && arr[right] < arr[smallest]) smallest = right;
            if (smallest == i) break;
            T temp = arr[i];
            arr[i] = arr[smallest];
            arr[smallest] = temp;
            i = smallest;
        }
    }

public:
    // Creates a heap with the given max capacity (default 1000). Time: O(1).
    MinHeap(int capacity = 1000) {
        this->capacity = capacity;
        this->count = 0;
        this->arr = new T[capacity];
    }

    // Frees the heap array. Time: O(1).
    ~MinHeap() {
        delete[] arr;
    }

    // Copying is disabled to avoid shallow-copy bugs (student-level rule).
    MinHeap(const MinHeap<T>&) = delete;
    MinHeap<T>& operator=(const MinHeap<T>&) = delete;

    // Inserts value into the heap. Returns false (and prints a warning) when full. Time: O(log n).
    bool insert(const T& value) {
        if (count == capacity) {
            printf("MinHeap::insert warning: heap is full\n");
            return false;
        }
        arr[count] = value;
        siftUp(count);
        count++;
        return true;
    }

    // Removes and returns the smallest item. If empty, prints a warning and returns T() (never crashes). Time: O(log n).
    T extractMin() {
        if (isEmpty()) {
            printf("MinHeap::extractMin warning: heap is empty\n");
            return T();
        }
        T min = arr[0];
        count--;
        arr[0] = arr[count];
        siftDown(0);
        return min;
    }

    // Returns the smallest item without removing it. If empty, prints a warning and returns a static empty value. Time: O(1).
    const T& peek() const {
        if (isEmpty()) {
            printf("MinHeap::peek warning: heap is empty\n");
            static T emptyValue = T();
            return emptyValue;
        }
        return arr[0];
    }

    // Returns true if the heap has no items. Time: O(1).
    bool isEmpty() const {
        return count == 0;
    }

    // Returns the number of items in the heap. Time: O(1).
    int size() const {
        return count;
    }
};
