#include "LeaderBoard.h"

LeaderBoard::LeaderBoard() { 
	entryCount = 0;
}
//Reads flights.txt and adds every valid flight to the registry
bool LeaderBoard::loadFlights(const string& filename, Registration& reg) {
    ifstream file(filename.c_str());
    if (!file) {
        cout << "[ATC Error] Cannot open " << filename << "\n";
        return false;
    }
    string line;
    getline(file, line);
    while (getline(file, line)) {
        if (trimText(line) == "") continue;
        string p[MAX_PARTS];
        if (splitLine(line, '|', p, MAX_PARTS) < 11) {
            cout << "[ATC Error] Skipped bad flight line: " << line << "\n";
            continue;
        }
        Flight* f = new Flight();
        f->callsign = p[0];
        f->aircraftType = p[1];
        f->airline = p[2];
        f->origin = p[3];
        f->destination = p[4];
        f->passengerCount = toInt(p[5]);
        f->fuelRemaining = toInt(p[6]);
        f->currentSector = p[7];
        f->assignedRunway = p[8];
        f->priorityLevel = toInt(p[9]);
        f->arrivalTick = toInt(p[10]);
        if (f->priorityLevel < 1 || f->priorityLevel > 9 || f->fuelRemaining < 0 || f->arrivalTick < 0 ||
            f->callsign == "" || reg.findFlight(f->callsign) != nullptr) {
            cout << "[ATC Error] Skipped invalid flight: " << f->callsign << "\n";
            delete f;
            continue;
        }
		// Flights arriving later than tick 0 start as status 4, others as 0
        f->status = (f->arrivalTick > 0) ? 4 : 0;
        reg.addFlight(f);
    }
    return true;
}
//// Reads crew.txt and adds each crew member to the registry
bool LeaderBoard::loadCrew(const string& filename, Registration& reg) {
    ifstream file(filename.c_str());
    if (!file) {
        cout << "[ATC Error] Cannot open " << filename << "\n";
        return false;
    }
    string line;
    getline(file, line);
    while (getline(file, line)) {
        if (trimText(line) == "") continue;
        string p[MAX_PARTS];
        if (splitLine(line, '|', p, MAX_PARTS) < 4) {
            cout << "[ATC Error] Skipped bad crew line: " << line << "\n";
            continue;
        }
        Crew* c = new Crew();
        c->employeeID = p[0];
        c->name = p[1];
        c->role = p[2];
        c->assignedCallsign = p[3];
        reg.addCrew(c);
    }
    return true;
}
//adds each corridor (From|To|Weight) to the graph
bool LeaderBoard::loadAirspace(const string& filename, SpaceGraph& graph) {
    ifstream file(filename.c_str());
    if (!file) {
        cout << "[ATC Error] Cannot open " << filename << "\n";
        return false;
    }
    string line;
    getline(file, line);
    while (getline(file, line)) {
        if (trimText(line) == "") continue;
        string p[MAX_PARTS];
        if (splitLine(line, '|', p, MAX_PARTS) < 3 || toInt(p[2]) <= 0) {
            cout << "[ATC Error] Skipped bad corridor line: " << line << "\n";
            continue;
        }
        graph.addCorridor(p[0], p[1], toInt(p[2]));
    }
    return true;
}
//Reads scenario.txt into the events array(Tick | EventType | Target)
int LeaderBoard::loadScenario(const string& filename, ScenarioEvent events[]) {
    ifstream file(filename.c_str());
    if (!file) {
        cout << "[ATC Error] Cannot open " << filename << "\n";
        return 0;
    }
    int count = 0;
    string line;
    getline(file, line);
    while (getline(file, line) && count < MAX_EVENTS) {
        if (trimText(line) == "") continue;
        string p[MAX_PARTS];
        if (splitLine(line, '|', p, MAX_PARTS) < 3 || toInt(p[0]) < 0) {
            cout << "[ATC Error] Skipped bad scenario line: " << line << "\n";
            continue;
        }
        events[count].tick = toInt(p[0]);
        events[count].eventType = p[1];
        events[count].target = p[2];
        count++;
    }
    return count;
}

string LeaderBoard::getTodayDate() {
    time_t now = time(0);
    tm* t = localtime(&now);
    return twoDigits(t->tm_mday) + "-" + twoDigits(t->tm_mon + 1) + "-" + twoDigits((t->tm_year + 1900) % 100);
}
//Converts a DD-MM-YY date into a number (YYMMDD) so dates can be compared
int LeaderBoard::dateKey(const string& date) {
    string p[3];
    if (splitLine(date, '-', p, 3) < 3) return 0;
    return toInt(p[2]) * 10000 + toInt(p[1]) * 100 + toInt(p[0]);
}
//Loads all past results from leaderboard.txt into the entries array
void LeaderBoard::loadEntries() {
    entryCount = 0;
    ifstream file((DATA_PATH + "leaderboard.txt").c_str());
    if (!file) return;
    string line;
    getline(file, line);
    while (getline(file, line) && entryCount < 200) {
        string p[MAX_PARTS];
        if (splitLine(line, '|', p, MAX_PARTS) < 9) continue;
        LeaderEntry& e = entries[entryCount];
        e.rank = toInt(p[0]);
        e.cro = p[1];
        e.result = p[2];
        e.cred = toInt(p[3]);
        e.ticks = toInt(p[4]);
        e.crash = toInt(p[5]);
        e.hijack = toInt(p[6]);
        e.breach = toInt(p[7]);
        e.date = p[8];
        entryCount++;
    }
}
// Returns true if entry a should be ranked above entry b.
// Order: WIN before LOSE, higher credibility, more ticks, newer date, then later entry
bool LeaderBoard::isBetter(const LeaderEntry& a, const LeaderEntry& b) {
    bool aWin = (a.result == "WIN");
    bool bWin = (b.result == "WIN");
    if (aWin != bWin) return aWin;
    if (a.cred != b.cred) return a.cred > b.cred;
    if (a.ticks != b.ticks) return a.ticks > b.ticks;
    if (dateKey(a.date) != dateKey(b.date)) return dateKey(a.date) > dateKey(b.date);
    return a.rank > b.rank;
}

void LeaderBoard::sortEntries() {
    for (int i = 0; i < entryCount - 1; i++) {
        for (int j = 0; j < entryCount - 1 - i; j++) {
            if (isBetter(entries[j + 1], entries[j])) {
                LeaderEntry temp = entries[j];
                entries[j] = entries[j + 1];
                entries[j + 1] = temp;
            }
        }
    }
}

void LeaderBoard::saveResult(const string& commander, const string& result, int credibility,
                             int ticks, int crashes, int hijacks, int breaches) {
    loadEntries();
    string path = DATA_PATH + "leaderboard.txt";
    ifstream check(path.c_str());
    bool exists = (bool)check;
    check.close();

    ofstream file(path.c_str(), ios::app);
    if (!file) {
        cout << "[ATC Error] Cannot write leaderboard.txt\n";
        return;
    }
    if (!exists) file << "#|CRO|Result|Cred|Ticks|Crash|Hijack|Breach|Date\n";
    file << entryCount + 1 << "|" << commander << "|" << result << "|" << credibility << "|" << ticks << "|"
         << crashes << "|" << hijacks << "|" << breaches << "|" << getTodayDate() << "\n";
}

void LeaderBoard::displayLeaderboard() {
    loadEntries();
    if (entryCount == 0) {
        cout << "No results yet.\n";
        return;
    }
    sortEntries();
    cout << padRight("Rank", 6) << padRight("CRO", 16) << padRight("Result", 8) << padRight("Cred", 6)
         << padRight("Ticks", 7) << padRight("Crash", 7) << padRight("Hijack", 8) << padRight("Breach", 8) << "Date\n";
    for (int i = 0; i < entryCount; i++) {
        LeaderEntry& e = entries[i];
        cout << padRight(intToString(i + 1), 6) << padRight(e.cro, 16) << padRight(e.result, 8)
             << padRight(intToString(e.cred), 6) << padRight(intToString(e.ticks), 7)
             << padRight(intToString(e.crash), 7) << padRight(intToString(e.hijack), 8)
             << padRight(intToString(e.breach), 8) << e.date << "\n";
    }
}
