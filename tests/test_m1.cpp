// tests/test_m1.cpp - M1 core tests for Queue, Stack, MinHeap
// Compile: g++ -std=c++17 -Isrc tests\test_m1.cpp -o tests\test_m1.exe

#include <cstdio>
#include "common.h"
#include "ds/queue.h"
#include "ds/stack.h"
#include "ds/minheap.h"

int passCount = 0;
int failCount = 0;

// Prints PASS/FAIL for one condition and updates the summary counters. Time: O(1).
static void check(bool ok, const char* name) {
    if (ok) {
        printf("PASS: %s\n", name);
        passCount++;
    } else {
        printf("FAIL: %s\n", name);
        failCount++;
    }
}

int main() {
    // ---- Queue<int>: order, size, isEmpty, empty-pop safety ----
    Queue<int> q;
    check(q.isEmpty() == true, "queue starts empty");
    check(q.size() == 0, "queue size is 0");

    q.enqueue(10);
    q.enqueue(20);
    q.enqueue(30);
    check(q.size() == 3, "queue size after 3 enqueues is 3");
    check(q.isEmpty() == false, "queue is not empty");

    check(q.dequeue() == 10, "queue FIFO: first dequeue is 10");
    check(q.dequeue() == 20, "queue FIFO: second dequeue is 20");
    check(q.dequeue() == 30, "queue FIFO: third dequeue is 30");
    check(q.isEmpty() == true, "queue empty after draining");
    check(q.size() == 0, "queue size is 0 after draining");

    int emptyDeq = q.dequeue(); // prints warning, must not crash
    check(emptyDeq == 0, "queue dequeue on empty returns T()");

    // ---- Stack<int>: LIFO, top, size, empty-pop safety ----
    Stack<int> st;
    check(st.isEmpty() == true, "stack starts empty");

    st.push(1);
    st.push(2);
    st.push(3);
    check(st.size() == 3, "stack size after 3 pushes is 3");
    check(st.top() == 3, "stack top is last pushed value (3)");

    check(st.pop() == 3, "stack LIFO: first pop is 3");
    check(st.pop() == 2, "stack LIFO: second pop is 2");
    check(st.pop() == 1, "stack LIFO: third pop is 1");
    check(st.isEmpty() == true, "stack empty after draining");

    int emptyPop = st.pop(); // prints warning, must not crash
    check(emptyPop == 0, "stack pop on empty returns T()");

    // ---- MinHeap<int>: order, size, peek, empty-safe ----
    MinHeap<int> heap;
    check(heap.isEmpty() == true, "heap starts empty");
    check(heap.size() == 0, "heap size is 0");

    heap.insert(5);
    heap.insert(3);
    heap.insert(8);
    heap.insert(1);
    heap.insert(9);
    check(heap.size() == 5, "heap size after 5 inserts is 5");
    check(heap.peek() == 1, "heap peek returns min (1) without removing");
    check(heap.size() == 5, "heap size still 5 after peek");

    check(heap.extractMin() == 1, "heap extractMin: 1");
    check(heap.extractMin() == 3, "heap extractMin: 3");
    check(heap.extractMin() == 5, "heap extractMin: 5");
    check(heap.extractMin() == 8, "heap extractMin: 8");
    check(heap.extractMin() == 9, "heap extractMin: 9");
    check(heap.isEmpty() == true, "heap empty after draining");

    int emptyMin = heap.extractMin(); // prints warning, must not crash
    check(emptyMin == 0, "heap extractMin on empty returns T()");

    // ---- MinHeap<int>: full heap returns false ----
    MinHeap<int> small(2);
    check(small.insert(7) == true, "small heap insert ok");
    check(small.insert(4) == true, "small heap insert ok");
    check(small.insert(9) == false, "small heap insert fails when full");
    check(small.size() == 2, "small heap size stays 2 when full");
    check(small.extractMin() == 4, "small heap extractMin: 4");
    check(small.insert(9) == true, "small heap insert ok after freeing slot");
    check(small.extractMin() == 7, "small heap extractMin: 7");
    check(small.extractMin() == 9, "small heap extractMin: 9");

    // ---- MinHeap<Alert>: severity first, then earlier time on ties ----
    IPv4 ipA = ipFromString("10.0.0.1");
    IPv4 ipB = ipFromString("10.0.0.2");

    Alert lowLate{ 1, 200, ipA, -1, ALERT_PORTSCAN, SEV_HIGH };    // sev 2, time 200
    Alert highEarly{ 2, 50, ipB, 3, ALERT_BLACKLIST, SEV_CRITICAL }; // sev 1, time 50 (most critical)
    Alert highLate{ 3, 100, ipA, 2, ALERT_FLOOD, SEV_HIGH };        // sev 2, time 100 (same sev as lowLate, earlier time)

    MinHeap<Alert> alertHeap;
    alertHeap.insert(lowLate);
    alertHeap.insert(highEarly);
    alertHeap.insert(highLate);
    check(alertHeap.size() == 3, "alert heap size is 3");

    Alert first = alertHeap.extractMin();
    check(first.id == 2 && first.time == 50, "most critical alert comes out first");

    Alert second = alertHeap.extractMin();
    check(second.id == 3 && second.time == 100, "equal severity broken by earlier time");

    Alert third = alertHeap.extractMin();
    check(third.id == 1 && third.time == 200, "later time comes out last");
    check(alertHeap.isEmpty() == true, "alert heap empty after draining");

    printf("\n==============================\n");
    printf("Summary: %d passed, %d failed, %d total\n", passCount, failCount, passCount + failCount);
    printf("==============================\n");

    return (failCount == 0) ? 0 : 1;
}