#include "RadarSweep.h"

IntQueue::IntQueue() { front = 0; rear = 0; count = 0; }

void IntQueue::enqueue(int value) {
    if (count >= MAX_SECTORS * 2) return;
    data[rear] = value;
    rear = (rear + 1) % (MAX_SECTORS * 2);
    count++;
}

int IntQueue::dequeue() {
    if (count == 0) return -1;
    int value = data[front];
    front = (front + 1) % (MAX_SECTORS * 2);
    count--;
    return value;
}

bool IntQueue::isEmpty() { return count == 0; }

IntStack::IntStack() { topIndex = -1; }

void IntStack::push(int value) {
    if (topIndex >= MAX_SECTORS * 2 - 1) return;
    data[++topIndex] = value;
}

int IntStack::pop() {
    if (topIndex < 0) return -1;
    return data[topIndex--];
}

bool IntStack::isEmpty() { return topIndex == -1; }

RadarSweep::RadarSweep(SpaceGraph* g) { graph = g; }

int RadarSweep::bfsFrom(const string& sourceSector) {
    int start = graph->getSectorIndex(sourceSector);
    if (start < 0) {
        cout << "[ATC Error] Sector not found.\n";
        return 0;
    }
    bool visited[MAX_SECTORS] = {false};
    int level[MAX_SECTORS] = {0};
    IntQueue queue;
    queue.enqueue(start);
    visited[start] = true;
    int visitedCount = 0;
    int currentLevel = -1;
    cout << "BFS from " << graph->getSectorName(start) << ":\n";
    while (!queue.isEmpty()) {
        int u = queue.dequeue();
        visitedCount++;
        if (level[u] != currentLevel) {
            if (currentLevel != -1) cout << "\n";
            currentLevel = level[u];
            cout << "  Level " << currentLevel << ":";
        }
        cout << " " << graph->getSectorName(u) << ";";
        for (AdjNode* n = graph->getNeighbors(u); n != nullptr; n = n->next) {
            if (!n->disabled && !visited[n->destination]) {
                visited[n->destination] = true;
                level[n->destination] = level[u] + 1;
                queue.enqueue(n->destination);
            }
        }
    }
    cout << "\n";
    cout << "Visited " << visitedCount << " sectors.\n";
    return visitedCount;
}

void RadarSweep::dfsFrom(const string& sourceSector) {
    int start = graph->getSectorIndex(sourceSector);
    if (start < 0) {
        cout << "[ATC Error] Sector not found.\n";
        return;
    }
    bool visited[MAX_SECTORS] = {false};
    IntStack stack;
    stack.push(start);
    cout << "DFS from " << graph->getSectorName(start) << ":\n  ";
    bool first = true;
    while (!stack.isEmpty()) {
        int u = stack.pop();
        if (visited[u]) continue;
        visited[u] = true;
        if (!first) cout << " -> ";
        cout << graph->getSectorName(u);
        first = false;
        for (AdjNode* n = graph->getNeighbors(u); n != nullptr; n = n->next)
            if (!n->disabled && !visited[n->destination]) stack.push(n->destination);
    }
    cout << "\n";
}

bool RadarSweep::isReachable(const string& from, const string& to) {
    int start = graph->getSectorIndex(from);
    int target = graph->getSectorIndex(to);
    if (start < 0 || target < 0) return false;
    bool visited[MAX_SECTORS] = {false};
    IntQueue queue;
    queue.enqueue(start);
    visited[start] = true;
    while (!queue.isEmpty()) {
        int u = queue.dequeue();
        if (u == target) return true;
        for (AdjNode* n = graph->getNeighbors(u); n != nullptr; n = n->next) {
            if (!n->disabled && !visited[n->destination]) {
                visited[n->destination] = true;
                queue.enqueue(n->destination);
            }
        }
    }
    return false;
}

bool RadarSweep::searchMissingFlight(const string& lastKnownSector) {
    int start = graph->getSectorIndex("Control Tower");
    int target = graph->getSectorIndex(lastKnownSector);
    if (start < 0 || target < 0) return false;
    bool visited[MAX_SECTORS] = {false};
    int parent[MAX_SECTORS];
    for (int i = 0; i < MAX_SECTORS; i++) parent[i] = -1;
    IntQueue queue;
    queue.enqueue(start);
    visited[start] = true;
    while (!queue.isEmpty()) {
        int u = queue.dequeue();
        for (AdjNode* n = graph->getNeighbors(u); n != nullptr; n = n->next) {
            if (!n->disabled && !visited[n->destination]) {
                visited[n->destination] = true;
                parent[n->destination] = u;
                queue.enqueue(n->destination);
            }
        }
    }
    if (!visited[target]) return false;
    int path[MAX_SECTORS];
    int length = 0;
    for (int v = target; v != -1; v = parent[v]) path[length++] = v;
    cout << "Path: ";
    for (int i = length - 1; i >= 0; i--) {
        cout << graph->getSectorName(path[i]);
        if (i > 0) cout << " -> ";
    }
    cout << "\n";
    return true;
}

void RadarSweep::sectorsWithinHops(const string& source, int hops) {
    int start = graph->getSectorIndex(source);
    if (start < 0) return;
    bool visited[MAX_SECTORS] = {false};
    int level[MAX_SECTORS] = {0};
    IntQueue queue;
    queue.enqueue(start);
    visited[start] = true;
    cout << "Sectors within " << hops << " hops of " << graph->getSectorName(start) << ":";
    while (!queue.isEmpty()) {
        int u = queue.dequeue();
        if (level[u] > hops) continue;
        cout << " " << graph->getSectorName(u) << ";";
        for (AdjNode* n = graph->getNeighbors(u); n != nullptr; n = n->next) {
            if (!n->disabled && !visited[n->destination]) {
                visited[n->destination] = true;
                level[n->destination] = level[u] + 1;
                queue.enqueue(n->destination);
            }
        }
    }
    cout << "\n";
}
