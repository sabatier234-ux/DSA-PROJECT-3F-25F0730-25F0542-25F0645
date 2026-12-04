// RadarSweep.h - Module 7: BFS, DFS and missing-flight search (Student 2)
#ifndef RADARSWEEP_H
#define RADARSWEEP_H
#include "Common.h"
#include "SpaceGraph.h"

// Small custom queue of ints (used by BFS)
class IntQueue {
private:
    int data[MAX_SECTORS * 2];
    int front, rear, count;
public:
    IntQueue();
    void enqueue(int value);
    int  dequeue();
    bool isEmpty();
};

// Small custom stack of ints (used by DFS)
class IntStack {
private:
    int data[MAX_SECTORS * 2];
    int topIndex;
public:
    IntStack();
    void push(int value);
    int  pop();
    bool isEmpty();
};

class RadarSweep {
private:
    SpaceGraph* graph;

public:
    RadarSweep(SpaceGraph* g);

    int  bfsFrom(const string& sourceSector);        // prints level by level, returns visited count
    void dfsFrom(const string& sourceSector);        // prints depth-first order
    bool isReachable(const string& from, const string& to);
    bool searchMissingFlight(const string& lastKnownSector);   // BFS from Control Tower
    void sectorsWithinHops(const string& source, int hops);    // e.g. 2 hops from the tower
};

#endif
