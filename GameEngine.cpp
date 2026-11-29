#include "GameEngine.h"

static const char* missingNames[4]   = {"MH370", "PK404", "FT739", "GA542"};
static const char* missingSectors[4] = {"Restricted Zone", "Syntax Sector (West)", "Cache Fly (East)", "Air Segment (North)"};
static const int   missingWindow[4]  = {6, 9, 13, 15};
static const int   missingCred[4]    = {63, 54, 40, 38};

static const char* hijackerNames[3]  = {"Dart Jet", "Overflow Jet", "Dangling Jet"};
static const char* hijackerMotive[3] = {"Political", "Criminal", "Unknown"};
static const char* cyberNames[3]     = {"Phantom Root", "Leak Air", "Crack Heap"};
static const char* cyberMotive[3]    = {"Radar Tampering", "Communication Jamming", "Control Tower Intrusion"};

static const char* randomTypes[4]    = {"Airbus A320neo", "Viking DHC-8", "ATR 72", "MedEvac-1"};
static const char* randomRunways[4]  = {"Runway 12", "Runway 04", "Runway 17", "Runway 09"};

// ---------------------------------------------------------------- setup

GameEngine::GameEngine() {
    leaderboard = new LeaderBoard();
    createModules();
    setDefaultRules();
    eventCount = 0;
    inputClosed = false;
    gameOver = false;
  //for random values 
    srand((unsigned)time(0));
}

GameEngine::~GameEngine() {
    destroyModules();
    delete leaderboard;
}

void GameEngine::createModules() {
    registry = new Registration();
    dispatcher = new EmergencyLanding();
    history = new CommandHistory(registry);
    bst = new BSTflight();
    avl = new AVLflight();
    graph = new SpaceGraph();
    radar = new RadarSweep(graph);
    router = new RouteFinder(graph);
    mst = new RadarMST(graph);
    missingList = nullptr;
}

void GameEngine::destroyModules() {
    delete mst;
    delete router;
    delete radar;
    delete graph;
    delete avl;
    delete bst;
    delete history;
    delete dispatcher;
    delete registry;

    while (missingList != nullptr) {          //freeing missing flight list node by node
        MissingFlight* next = missingList->next;
        delete missingList;
        missingList = next;
    }
}

void GameEngine::setDefaultRules() {
    rules.maxTicks = 30;
    rules.startingCred = 100;
    rules.wrongCommandPenalty = 5;
    rules.failedHijackPenalty = 20;
    rules.failedCyberPenalty = 15;
    rules.nonEmergencyRunwayPenalty = 10;
    rules.crashPenalty = 50;
    rules.hijackGain = 20;
    rules.cyberGain = 15;
    rules.warGain = 30;
    rules.missingGain = 20;
    rules.landingGain = 2;
}

void GameEngine::loadRules() {
    setDefaultRules();
    ifstream file((DATA_PATH + "rules.txt").c_str());
    if (!file) {
        cout << "[ATC Error] rules.txt missing, using default rules.\n";
        return;
    }

    
    string line;
    while (getline(file, line)) {
        string p[2];
        if (splitLine(line, '=', p, 2) < 2) continue;
        string key = trimText(p[0]);
        int value = toInt(trimText(p[1]));
        if (value < 0) continue;
        if (key == "Max Ticks") rules.maxTicks = value;
        else if (key == "Starting Credibility") 
              rules.startingCred = value;
        else if (key == "Wrong Command Penalty") 
              rules.wrongCommandPenalty = value;
        else if (key == "Failed Hijack Penalty") rules.failedHijackPenalty = value;
        else if (key == "Failed Cyber Penalty") rules.failedCyberPenalty = value;
        else if (key == "Non Emergency Runway Penalty") rules.nonEmergencyRunwayPenalty = value;
        else if (key == "Crash Penalty") rules.crashPenalty = value;
        else if (key == "Hijack Counter Gain") 
              rules.hijackGain = value;
        else if (key == "Cyber Counter Gain") 
              rules.cyberGain = value;
        else if (key == "War Counter Gain") rules.warGain = value;
        else if (key == "Missing Found Gain") rules.missingGain = value;
        else if (key == "Safe Landing Gain") rules.landingGain = value;
    }

    // Guard against a zero or invalid value coming from the file.
    if (rules.maxTicks < 1) rules.maxTicks = 30;
    if (rules.startingCred < 1) rules.startingCred = 100;
}

bool GameEngine::loadAllFiles() {
    bool ok = true;
    if (!leaderboard->loadAirspace(DATA_PATH + "airspace.txt", *graph)) 
                ok = false;
    if (!leaderboard->loadFlights(DATA_PATH + "flights.txt", *registry)) ok = false;
    leaderboard->loadCrew(DATA_PATH + "crew.txt", *registry);
    eventCount = leaderboard->loadScenario(DATA_PATH + "scenario.txt", events);

    //loading each file into avl and bst
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next) {
        bst->insert(f);
        avl->insert(f);
        if (f->status == 0) addToDispatch(f);
    }
    return ok;
}

bool GameEngine::printFile(const string& filename) {
    ifstream file(filename.c_str());
    if (!file) return false;
    string line;
    while (getline(file, line)) cout << line << "\n";
    return true;
}

void GameEngine::showAbout() {
    if (!printFile(DATA_PATH + "about.txt")) 
          cout << "[ATC Error] about.txt missing.\n";
}

void GameEngine::showRules() {
    if (!printFile(DATA_PATH + "rules.txt")) 
          cout << "[ATC Error] rules.txt missing, default rules apply.\n";
}

void GameEngine::resetGameState() {
    // rebuilding so a new game never gets old data
    destroyModules();
    createModules();
    loadRules();

    credibility = rules.startingCred;
    tick = 1;
    actionsLeft = 2;
    flightsLanded = 0;
    emergenciesResolved = 0;
    crashes = 0;
    hijacks = 0;
    breaches = 0;
    missingFound = 0;
    warCountered = 0;

//random arrival
nextSpawnTick = 3 + rand() % 3;

    cyberActive = false;
    cyberSector = "";
    cyberStart = -1;
    corridorDisabled = false;
    disabledFrom = -1;
    disabledTo = -1;

    gameOver = false;
    playerWon = false;
    turnEnded = false;
    failureCause = "";
}

// ---------------------------------------------------------------- helpers

string GameEngine::readLine(const string& prompt) {
    cout << prompt;
    string line;
    if (!getline(cin, line)) {
        inputClosed = true;
        return "";
    }
    return trimText(line);
}

int GameEngine::readInt(const string& prompt) {
    return toInt(readLine(prompt));
}

void GameEngine::printBorder() {
    cout << "+==========================================================+\n";
}

void GameEngine::printBoxLine(const string& text) {
    string line = "|  " + text;
//manages box display
while (line.size() < 59) line += ' ';
    cout << line << "|\n";
}

string GameEngine::makeRunwayName(const string& text) {
    if (text.compare(0, 6, "Runway") == 0) return text;
    return "Runway " + text;
}

bool GameEngine::isActive(Flight* f) {
    return f != nullptr && (f->status == 0 || f->status == 3);
}

void GameEngine::addToDispatch(Flight* f) {
    if (f->priorityLevel == 9) dispatcher->enqueueNormal(f);
    else dispatcher->insertEmergency(f);
}

void GameEngine::removeFromDispatch(Flight* f) {
    dispatcher->removeFromQueue(f->callsign);
    dispatcher->removeFromHeap(f->callsign);
}

void GameEngine::resyncDispatch(Flight* f) {
    // removes from both containers, makes flight ends up in the right one after priority change
    removeFromDispatch(f);
    if (f->status == 0) addToDispatch(f);
}

void GameEngine::registerFlight(Flight* f) {
    registry->addFlight(f);
    bst->insert(f);
    avl->insert(f);
    addToDispatch(f);
    history->logCommand("Register Aircraft", f->callsign, tick);
}

Flight* GameEngine::createRandomFlight(const string& callsign, int priority) {
    Flight* f = new Flight();
    f->callsign = callsign;
    f->aircraftType = randomTypes[rand() % 4];
    f->airline = "BlackBox";
    f->origin = "Outbound";
    f->destination = "BitLand";
    f->passengerCount = 40 + rand() % 150;
    f->fuelRemaining = 8 + rand() % 8;

    // rolls until start is neither runway nor the restricted
    int sector = rand() % graph->getSectorCount();
    while (graph->isRunway(sector) || graph->getSectorName(sector).compare(0, 10, "Restricted") == 0)
        sector = rand() % graph->getSectorCount();
    f->currentSector = graph->getSectorName(sector);
    f->assignedRunway = randomRunways[rand() % 4];
    f->arrivalTick = tick;
    f->priorityLevel = 9;
    f->status = 0;

    
    (void)priority;
    return f;
}

Flight* GameEngine::pickRandomNormalFlight() {
    int count = 0;
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next)
        if (f->status == 0 && f->priorityLevel == 9) count++;
    if (count == 0) return nullptr;
    int pick = rand() % count;
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next) {
        if (f->status == 0 && f->priorityLevel == 9) {
            if (pick == 0) return f;
            pick--;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------- events

void GameEngine::spawnScheduledEvents() {
    for (int i = 0; i < eventCount; i++)
        if (events[i].tick == tick) handleEvent(events[i]);
}

void GameEngine::handleEvent(const ScenarioEvent& e) {
    string type = e.eventType;
    if (type == "Cyber") { startCyber(e.target); return; }
    if (type == "Missing") { spawnMissing(e.target); return; }

    if (type == "War") {
        Flight* f = registry->findFlight(e.target);
        if (f != nullptr && f->status == 4) startWar(f);
        return;
    }

    int level = 0;
    if (type == "Hijack") level = 2;
    else if (type == "Fuel") level = 5;
    else if (type == "Medical") level = 6;
    else if (type == "Weather") level = 7;
    else if (type == "Mechanical") level = 8;
    if (level == 0) return;

    Flight* f = registry->findFlight(e.target);
    if (f == nullptr || f->status != 0 || f->priorityLevel != 9) f = pickRandomNormalFlight();
    if (f != nullptr) startEmergency(f, level);
}

void GameEngine::startEmergency(Flight* f, int level) {
    f->priorityLevel = level;
    f->alertTick = tick;
    resyncDispatch(f);
    printBorder();

    if (level == 2) {
        int g = rand() % 3;
        printBoxLine("*** MAYDAY MAYDAY MAYDAY ***");
        printBoxLine(f->callsign + ": suspected hijack, squawking 7500.");
        printBoxLine(string("THREAT:    ") + hijackerNames[g] + " (" + hijackerMotive[g] + " motive)");
        printBoxLine("PRIORITY:  HIJACK (Level 2)   WINDOW: 3 ticks");
    } else if (level == 5) {
        printBoxLine("*** PAN-PAN PAN-PAN PAN-PAN ***");
        printBoxLine(f->callsign + ": bingo fuel, requesting immediate landing.");
        printBoxLine("PRIORITY:  FUEL (Level 5)   WINDOW: 5 ticks");
    } else if (level == 6) {
        printBoxLine("*** MAYDAY MAYDAY MAYDAY ***");
        printBoxLine(f->callsign + ": medical emergency on board.");
        printBoxLine("PRIORITY:  MEDICAL (Level 6)   WINDOW: 4 ticks");
    } else if (level == 7) {
        printBoxLine("*** PAN-PAN PAN-PAN PAN-PAN ***");
        printBoxLine(f->callsign + ": weather diversion needed.");
        printBoxLine("PRIORITY:  WEATHER (Level 7)   WINDOW: 4 ticks");
    } else {
        printBoxLine("*** PAN-PAN PAN-PAN PAN-PAN ***");
        printBoxLine(f->callsign + ": engine or system failure.");
        printBoxLine("PRIORITY:  MECHANICAL (Level 8)   WINDOW: 5 ticks");
    }
    printBorder();
}

void GameEngine::startWar(Flight* f) {
    f->status = 0;
    f->priorityLevel = 1;
    f->alertTick = tick;
    resyncDispatch(f);
    printBorder();
    printBoxLine("*** CHECK SIX - WAR EVENT ***");
    printBoxLine("THREAT:    NullAir hostile " + f->callsign);
    printBoxLine("LOCATION:  " + f->currentSector);
    printBoxLine("PRIORITY:  WAR (Level 1)   WINDOW: 2 ticks");
    printBoxLine("Failure:   Mission fail if not handled.");

    int sameSector = 0;
    for (Flight* o = registry->getHead(); o != nullptr; o = o->next)
        if (o != f && o->status == 0 && o->priorityLevel == 1 && o->currentSector == f->currentSector) 
          sameSector++;
    if (sameSector > 0) printBoxLine("FURBALL - multiple bandits in " + f->currentSector);
    printBorder();
}

void GameEngine::startCyber(const string& sector) {
    // only one cyber attack can be active at one time.
    if (cyberActive) return;
    cyberActive = true;
    cyberSector = sector;
    cyberStart = tick;
    corridorDisabled = false;
    int g = rand() % 3;
    printBorder();
    printBoxLine("*** CYBER ALERT ***");
    printBoxLine("Radar relay (" + sector + ") reports intrusion");
    printBoxLine(string("by ") + cyberNames[g] + " (" + cyberMotive[g] + ").");
    printBoxLine("PRIORITY:  CYBER (Level 3)   WINDOW: 2 ticks");
    printBoxLine("If not countered: 1 corridor disabled, then tower breach.");
    printBorder();
}

void GameEngine::spawnMissing(const string& name) {
    int index = -1;
    for (int i = 0; i < 4; i++)
        if (name == missingNames[i]) index = i;
    MissingFlight* m = new MissingFlight();
    m->flightName = name;
    m->lastKnownSector = (index >= 0) ? missingSectors[index] : "Control Tower";
    m->tickWindow = (index >= 0) ? missingWindow[index] : 9;
    m->credThreshold = (index >= 0) ? missingCred[index] : 50;
    m->spawnTick = tick;
    m->resolved = false;

    m->next = missingList;
    missingList = m;
    printBorder();
    printBoxLine("*** MISSING FLIGHT ***");
    printBoxLine(name + " lost radar contact over " + m->lastKnownSector + ".");
    printBoxLine("Squawk 7600. BFS search window: " + intToString(m->tickWindow) + " ticks.");
    printBoxLine("Credibility threshold: " + intToString(m->credThreshold) + "  (current: " + intToString(credibility) + ")");
    printBorder();
}

void GameEngine::spawnRandomFlight() {
    string callsign = "BB-" + intToString(100 + rand() % 900);
    while (registry->findFlight(callsign) != nullptr) callsign = "BB-" + intToString(100 + rand() % 900);
    Flight* f = createRandomFlight(callsign, 9);
    registerFlight(f);
    cout << "[New arrival] " << f->callsign << " (" << f->aircraftType << ") entered " << f->currentSector
         << ", fuel " << f->fuelRemaining << ".\n";
}

// ---------------------------------------------------------------- credibility and result

int GameEngine::penaltyAmount(int base) {
    return cyberActive ? base + 5 : base;
}

void GameEngine::changeCredibility(int amount) {
    credibility += amount;
    if (credibility > 200) credibility = 200;
    if (credibility < 0) credibility = 0;
    cout << "Credibility " << (amount >= 0 ? "+" : "") << amount << " -> " << credibility << ".\n";
    if (credibility <= 0) failGame("Credibility reached zero");
}

void GameEngine::wrongCommand(const string& reason) {
    cout << "[ATC Error] " << reason << "\n";
    changeCredibility(-penaltyAmount(rules.wrongCommandPenalty));
}

void GameEngine::failGame(const string& cause) {
    if (gameOver) return;
    gameOver = true;
    playerWon = false;
    failureCause = cause;
}

void GameEngine::showResultBox() {
    int ticksUsed = (tick > rules.maxTicks) ? rules.maxTicks : tick;
    printBorder();
    printBoxLine(playerWon ? "                       YOU WIN" : "                       YOU LOSE");
    printBorder();
    printBoxLine("CRO:                     " + croName);
    printBoxLine("Final Credibility:       " + intToString(credibility));
    printBoxLine("Ticks Used:              " + intToString(ticksUsed));
    printBoxLine("Flights Landed Safely:   " + intToString(flightsLanded));
    printBoxLine("Emergencies Resolved:    " + intToString(emergenciesResolved));
    printBoxLine("Crashes:                 " + intToString(crashes));
    printBoxLine("Hijacks:                 " + intToString(hijacks));
    printBoxLine("Breaches:                " + intToString(breaches));
    printBoxLine("Missing Found:           " + intToString(missingFound));
    printBoxLine("War Countered:           " + intToString(warCountered));
    if (!playerWon)
    printBoxLine("Failure Cause:           " + failureCause);
    printBorder();
}

void GameEngine::finishGame() {
    showResultBox();
    int ticksUsed = (tick > rules.maxTicks) ? rules.maxTicks : tick;
    leaderboard->saveResult(croName, playerWon ? "WIN" : "LOSE", credibility, ticksUsed, crashes, hijacks, breaches);
    cout << "Result saved to leaderboard.\n";
}

void GameEngine::landFlight(Flight* f) {
    string callsign = f->callsign;
    int priority = f->priorityLevel;
    string runway = f->assignedRunway;

//removal from every structure
    bst->remove(callsign);
    avl->remove(callsign);
    removeFromDispatch(f);
    registry->removeFlight(callsign);
    flightsLanded++;
    cout << callsign << " landed safely.\n";
    changeCredibility(rules.landingGain);

    if (priority < 9) {
        emergenciesResolved++;
        if (runway.compare(0, 9, "Runway 04") == 0 || runway.compare(0, 9, "Runway 17") == 0) {
            cout << "[ATC Error] Emergency landed on a non-emergency runway.\n";
            changeCredibility(-penaltyAmount(rules.nonEmergencyRunwayPenalty));
        }
    }
}

void GameEngine::crashFlight(Flight* f) {
    f->status = 2;
    crashes++;
    cout << "*** SQUAWK 7700 *** " << f->callsign << " has crashed!\n";
    changeCredibility(-penaltyAmount(rules.crashPenalty));
    failGame("Flight " + f->callsign + " crashed");
}

void GameEngine::adjustCounters(const string& name, int direction) {
//used by undo redo
    if (name == "Intercept War" || name == "Clear War") {
        warCountered += direction;
        emergenciesResolved += direction;
    } else if (name == "Intercept Hijack" || name == "Counter Cyber" || name == "Reroute Weather") {
        emergenciesResolved += direction;
    }
}

// ---------------------------------------------------------------- simulation

bool GameEngine::moveFlight(Flight* f) {
    int destination = graph->getSectorIndex(f->assignedRunway);
    int current = graph->getSectorIndex(f->currentSector);
    if (current == destination) {
        cout << "  " << f->callsign << " LANDED.\n";
        landFlight(f);
        return true;
    }

    if (f->moveTimer == 0) {
        Route route = router->findFastestRoute(f->currentSector, graph->getSectorName(destination));
        if (!route.found || route.pathLength < 2) {
            cout << "  " << f->callsign << " has no route to " << f->assignedRunway << ".\n";
            return false;
        }
        f->nextSector = route.sectors[1];
        f->moveTimer = graph->getWeight(current, graph->getSectorIndex(f->nextSector));
        if (f->moveTimer < 1) f->moveTimer = 1;
    }

    f->moveTimer--;
    if (f->moveTimer > 0) {
        cout << "  " << f->callsign << " is moving towards " << f->nextSector << ".\n";
        return false;
    }

    string from = f->currentSector;
    f->currentSector = f->nextSector;
    cout << "  " << f->callsign << " traversed " << from << " -> " << f->currentSector << ".\n";
    if (graph->getSectorIndex(f->currentSector) == destination) {
        cout << "  " << f->callsign << " LANDED.\n";
        landFlight(f);
        return true;
    }
    return false;
}

void GameEngine::advanceFlights() {
    cout << "Simulation advance:\n";
    registry->updateAllFlights();
    Flight* current = registry->getHead();
    while (current != nullptr && !gameOver) {
        Flight* next = current->next;
        if (current->status == 3) {
            if (moveFlight(current)) {
                current = next;
                continue;
            }
        }
        if (isActive(current) && current->fuelRemaining <= 0) crashFlight(current);
        current = next;
    }
}

void GameEngine::checkEscalations() {
    Flight* f = registry->getHead();
    while (f != nullptr && !gameOver) {
        if (isActive(f) && f->priorityLevel < 9 && f->alertTick >= 0) {
           int elapsed = tick - f->alertTick;
            int p = f->priorityLevel;
            if (p == 1 && elapsed >= 2) {
                breaches++;
                failGame("War failure: hostile " + f->callsign + " was not handled");
            } else if (p == 2 && elapsed >= 3) {
                hijacks++;
                changeCredibility(-penaltyAmount(rules.failedHijackPenalty));
                failGame("Hijack: " + f->callsign + " was not intercepted");
            } else if ((p == 5 || p == 8) && elapsed >= 5) {
                crashFlight(f);
            } else if (p == 7 && elapsed >= 4) {
                crashFlight(f);
            } else if (p == 6 && elapsed >= 4) {
                cout << "Passenger casualty on " << f->callsign << "!\n";
                changeCredibility(-penaltyAmount(rules.failedHijackPenalty));
                f->priorityLevel = 9;
                f->alertTick = -1;
                resyncDispatch(f);
            }
        }
        f = f->next;
    }

    if (cyberActive && !gameOver) {
        int elapsed = tick - cyberStart;
        if (elapsed >= 3) {
            graph->setTowerDegraded(true);
            breaches++;
            failGame("Cyber breach: control tower disabled");
        } else if (elapsed >= 2 && !corridorDisabled) {
            int sector = graph->getSectorIndex(cyberSector);
            if (sector < 0) sector = 0;
            AdjNode* n = graph->getNeighbors(sector);
            while (n != nullptr && n->disabled) n = n->next;
            if (n != nullptr) {
                disabledFrom = sector;
                disabledTo = n->destination;
                graph->disableCorridor(disabledFrom, disabledTo);
                cout << "Cyber attack disabled corridor " << graph->getSectorName(disabledFrom) << " <-> "
                     << graph->getSectorName(disabledTo) << ".\n";
            }
            corridorDisabled = true;
            changeCredibility(-penaltyAmount(rules.failedCyberPenalty));
        }
    }
}

void GameEngine::handleMissingFlights() {
    for (MissingFlight* m = missingList; m != nullptr && !gameOver; m = m->next) {
        if (!m->resolved && tick - m->spawnTick >= m->tickWindow) {
            cout << "*** " << m->flightName << " breached the Restricted Zone! Hijack-style alarm! ***\n";
            breaches++;
            failGame("Missing flight " + m->flightName + " breached the Restricted Zone");
        }
    }
}

void GameEngine::displayState() {
    int seconds = (tick - 1) * 30;
    int active = 0;
    int pending = 0;
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next) {
        if (isActive(f)) {
            active++;
            if (f->priorityLevel < 9) pending++;
        }
    }

    // unresolved missing flights and active cyber alert cause pending emergencies.
    for (MissingFlight* m = missingList; m != nullptr; m = m->next)
        if (!m->resolved) pending++;
    if (cyberActive) pending++;

    cout << "\n";
    printBorder();
    printBoxLine("TICK " + intToString(tick) + " / " + intToString(rules.maxTicks) + "   Time: " +
                 twoDigits(seconds / 60) + ":" + twoDigits(seconds % 60) + "   Actions: " + intToString(actionsLeft) + "/2");
    printBorder();
    printBoxLine("Credibility: " + intToString(credibility));
    printBoxLine("Active Flights: " + intToString(active) + "     Pending Emergencies: " + intToString(pending));
    if (cyberActive) printBoxLine("CYBER ALERT in " + cyberSector + " since tick " + intToString(cyberStart));
    printBorder();

    printBoxLine("RADAR");
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next) {
        if (!isActive(f)) continue;
        string line = "[" + f->currentSector + "] " + f->callsign + " " + f->aircraftType + " -> " + f->assignedRunway +
                      " F:" + intToString(f->fuelRemaining);
        if (f->status == 3) line += " (cleared)";
        if (f->priorityLevel < 9) line += " P" + intToString(f->priorityLevel);
        printBoxLine(line);
    }
    for (MissingFlight* m = missingList; m != nullptr; m = m->next) {
        if (!m->resolved) {
            int left = m->tickWindow - (tick - m->spawnTick);
            printBoxLine("MISSING " + m->flightName + " last seen " + m->lastKnownSector + " (" + intToString(left) + " ticks left)");
        }
    }
    printBorder();
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next)
        if (isActive(f) && f->fuelRemaining <= 3 && f->priorityLevel > 2)
            cout << "[WARNING] " << f->callsign << " is low on fuel (" << f->fuelRemaining << ")\n";
}

void GameEngine::endTurn() {
    cout << "[End Turn - advancing to next tick]\n";
    tick++;
    if (tick <= rules.maxTicks) cout << "\n--- TICK " << tick << " / " << rules.maxTicks << " ---\n";

    advanceFlights();
    if (!gameOver) checkEscalations();
    if (!gameOver) handleMissingFlights();
    if (gameOver) return;

    if (tick > rules.maxTicks) {
        playerWon = true;
        gameOver = true;
        return;
    }

    spawnScheduledEvents();
    if (tick >= nextSpawnTick) {
        spawnRandomFlight();
        nextSpawnTick = tick + 3 + rand() % 3;
    }

    actionsLeft = 2;
    turnEnded = false;
}

void GameEngine::consumeAction() {
    actionsLeft--;
    if (actionsLeft <= 0) {
        cout << "[No actions left - turn ends]\n";
        turnEnded = true;
    } else {
        cout << "[Actions left this turn: " << actionsLeft << "]\n";
    }
}

// ---------------------------------------------------------------- menus and loop

void GameEngine::mainMenu() {
    while (!inputClosed) {
        cout << "\n+==========================================================+\n";
        cout << "|                 MAYDAY-404 - MAIN MENU                   |\n";
        cout << "+==========================================================+\n";
        cout << "|  [1] New Game                                            |\n";
        cout << "|  [2] View Leaderboard                                    |\n";
        cout << "|  [3] About                                               |\n";
        cout << "|  [4] Rules                                               |\n";
        cout << "|  [5] Exit                                                |\n";
        cout << "+==========================================================+\n";
        int choice = readInt("Choice: ");
        if (inputClosed) return;
        if (choice == 1) newGame();
        else if (choice == 2) leaderboard->displayLeaderboard();
        else if (choice == 3) showAbout();
        else if (choice == 4) showRules();
        else if (choice == 5) {
            cout << "Thank you for playing MayDay-404!\n";
            return;
        } else cout << "[ATC Error] Invalid menu choice.\n";
    }
}

void GameEngine::newGame() {
//getting name until a valid name is enteed
    string name;
    while (true) {
        name = readLine("Enter CRO name: ");
        if (inputClosed) return;
        if (name == "") cout << "[ATC Error] Name cannot be empty.\n";
        else if (name.find(' ') != string::npos)
            cout << "[ATC Error] No spaces allowed. Use underscore (_) or dot (.) instead of a space.\n";
        else break;
    }

    resetGameState();
    croName = name;
    if (!loadAllFiles()) {
        cout << "[ATC Error] Required data files are missing. Cannot start the game.\n";
        return;
    }

    int active = 0;
    for (Flight* f = registry->getHead(); f != nullptr; f = f->next)
        if (f->status == 0) active++;
    cout << "Loading scenario... " << active << " flights active. " << rules.maxTicks << " ticks to survive.\n";
    cout << "Starting credibility: " << rules.startingCred << ". Win: survive all ticks. Lose: crash, hijack, cyber breach,"
         << " war failure or credibility zero.\n";
    spawnScheduledEvents();
    runGameLoop();
}

void GameEngine::runGameLoop() {
    while (!gameOver) {
        displayState();
        showGameMenu();
        turnEnded = false;
        while (!turnEnded && !gameOver) {
            int choice = readInt("Choice: ");
            if (inputClosed) {
                failGame("Input closed, CRO left the mission");
                break;
            }
            processChoice(choice);
        }
        if (!gameOver) endTurn();
    }
    finishGame();
}

void GameEngine::showGameMenu() {
    if (!printFile(DATA_PATH + "gamemenu.txt")) cout << "[ATC Error] gamemenu.txt missing. Enter an option from 1 to 24.\n";
}

void GameEngine::processChoice(int choice) {
    switch (choice) {
        case 1:  
            actionRegisterAircraft();
            break;
        case 2:  
            actionRegisterCrew(); 
            break;
        case 3:  actionSearchFlight(); break;
        case 4:  actionAddNormalArrival(); break;
        case 5:  actionAddEmergencyArrival(); break;
        case 6: 
              actionProcessNextLanding(); 
              break;
        case 7:  actionClearFlight(); break;
        case 8:  actionRerouteFlight(); break;
        case 9:  actionIntercept(); break;
        case 10: actionEscalatePriority(); break;
        case 11: actionCounterCyber(); break;
        case 12: actionUndo(); break;
        case 13: actionPendingArrivals(); break;
        case 14: registry->displayAllCrew(); break;
        case 15: registry->displayAllFlights(); break;
        case 16:
            graph->displayAdjacencyList();
            graph->displayAdjacencyMatrix();
            break;
        case 17: actionBFS(); break;
        case 18: actionDFS(); break;
        case 19: actionSearchMissing(); break;
        case 20: actionFastestRoute(); break;
        case 21: actionMST(); break;
        case 22: compareBSTandAVL(); break;
        case 23: turnEnded = true; break;
        case 24:
            failGame("CRO exited to the main menu");
            break;
        default:
            wrongCommand("Invalid menu choice.");
    }
}

// ---------------------------------------------------------------- menu actions

bool GameEngine::clearForRunway(Flight* f, const string& runwayName) {
    int runway = graph->getSectorIndex(runwayName);
    if (runway < 0 || !graph->isRunway(runway)) {
        wrongCommand("Runway does not exist.");
        return false;
    }
    Route route = router->findFastestRoute(f->currentSector, graph->getSectorName(runway));
    if (!route.found) {
        wrongCommand(f->callsign + " cannot reach that runway.");
        return false;
    }

    history->pushSnapshot(f, "Clear Flight");               //used so undo can reuse old state
    f->assignedRunway = runwayName;
    f->status = 3;
    f->moveTimer = 0;
    removeFromDispatch(f);
    history->logCommand("Clear Flight for " + runwayName, f->callsign, tick);
    cout << "CRO: \"" << f->callsign << ", cleared for landing " << runwayName << ".\"\n";
    cout << f->callsign << ": \"Wilco, cleared " << runwayName << ", " << f->callsign << ".\"\n";
    return true;
}

void GameEngine::actionRegisterAircraft() {
    string callsign = readLine("Callsign: ");
    if (callsign == "" || registry->findFlight(callsign) != nullptr) {
        wrongCommand("Callsign is empty or already registered.");
        return;
    }

    Flight* f = new Flight();
    f->callsign = callsign;
    f->aircraftType = readLine("Aircraft type: ");
    f->airline = readLine("Airline: ");
    f->origin = readLine("Origin: ");
    f->destination = readLine("Destination: ");

    int passengers = readInt("Passengers: ");
    int fuel = readInt("Fuel (ticks): ");
    int sector = graph->getSectorIndex(readLine("Current sector: "));
    string runwayText = readLine("Runway number: ");
    int runway = graph->getSectorIndex(makeRunwayName(runwayText));

    if (passengers < 0 || fuel < 1 || sector < 0 || graph->isRunway(sector) || runway < 0 || !graph->isRunway(runway)) {
        delete f;
        wrongCommand("Invalid aircraft details.");
        return;
    }

    f->passengerCount = passengers;
    f->fuelRemaining = fuel;
    f->currentSector = graph->getSectorName(sector);
    f->assignedRunway = makeRunwayName(runwayText);
    f->arrivalTick = tick;
    registerFlight(f);
    cout << callsign << " registered.\n";
    consumeAction();
}

void GameEngine::actionRegisterCrew() {
    string id = readLine("Employee ID: ");
    string name = readLine("Name: ");
    string role = readLine("Role: ");
    string callsign = readLine("Assigned callsign: ");
    if (id == "" || name == "" || registry->findFlight(callsign) == nullptr) {
        wrongCommand("Invalid crew details or flight not found.");
        return;
    }
    Crew* c = new Crew();
    c->employeeID = id;
    c->name = name;
    c->role = role;
    c->assignedCallsign = callsign;
    registry->addCrew(c);
    history->logCommand("Register Crew", callsign, tick);
    cout << name << " added to " << callsign << ".\n";
    consumeAction();
}

void GameEngine::actionSearchFlight() {
    string callsign = readLine("Callsign: ");
    Flight* f = registry->findFlight(callsign);
    if (f == nullptr) {
        registry->getHashTable().displayStats();
        wrongCommand("Flight not found.");
        return;
    }
    cout << "Flight " << f->callsign << " | " << f->aircraftType << " | " << f->airline << " | "
         << f->origin << " -> " << f->destination << "\n";
    cout << "Passengers: " << f->passengerCount << "  Fuel: " << f->fuelRemaining << "  Sector: " << f->currentSector
         << "  Runway: " << f->assignedRunway << "  Priority: " << f->priorityLevel << "\n";
    cout << "Pilot: " << registry->getPilotName(callsign) << "\n";
    cout << "Found in BST: " << (bst->search(callsign) != nullptr ? "yes" : "no") << ", AVL: "
         << (avl->search(callsign) != nullptr ? "yes" : "no") << "\n";
    registry->getHashTable().displayStats();
    consumeAction();
}

void GameEngine::actionAddNormalArrival() {
    string callsign = readLine("New callsign: ");
    if (callsign == "" || registry->findFlight(callsign) != nullptr) {
        wrongCommand("Callsign is empty or already registered.");
        return;
    }
    Flight* f = createRandomFlight(callsign, 9);
    registerFlight(f);
    cout << callsign << " added to the normal landing queue in " << f->currentSector << ".\n";
    consumeAction();
}

void GameEngine::actionAddEmergencyArrival() {
    string callsign = readLine("New callsign: ");
    int level = readInt("Emergency priority (1 War, 2 Hijack, 5 Fuel, 6 Medical, 7 Weather, 8 Mechanical): ");
    bool validLevel = (level == 1 || level == 2 || (level >= 5 && level <= 8));
    if (callsign == "" || registry->findFlight(callsign) != nullptr || !validLevel) {
        wrongCommand("Invalid callsign or priority.");
        return;
    }

    Flight* f = createRandomFlight(callsign, 9);
    registerFlight(f);
    if (level == 1) startWar(f);
    else startEmergency(f, level);
    consumeAction();
}

void GameEngine::actionProcessNextLanding() {
  
    Flight* f = nullptr;
    while (true) {
        f = dispatcher->processNextLanding();
        if (f == nullptr || f->status == 0) break;
    }
    if (f == nullptr) {
        wrongCommand("No flights are waiting to land.");
        return;
    }

    if (f->priorityLevel <= 2) {
        dispatcher->insertEmergency(f);
        wrongCommand(f->callsign + " is hostile or hijacked. Intercept it first.");
        return;
    }
    cout << "Next landing: " << f->callsign << "\n";

    if (clearForRunway(f, f->assignedRunway)) consumeAction();
    else addToDispatch(f);
}

void GameEngine::actionClearFlight() {
    string callsign = readLine("Callsign: ");
    Flight* f = registry->findFlight(callsign);
    if (!isActive(f)) {
        wrongCommand("Flight not found.");
        return;
    }

    if (f->priorityLevel == 1) {
        history->pushSnapshot(f, "Clear War");
        f->status = 5;
        removeFromDispatch(f);
        warCountered++;
        emergenciesResolved++;
        history->logCommand("Clear War Aircraft", callsign, tick);
        cout << "CRO: \"" << callsign << ", bandit cleared out of the airspace.\"\n";
        changeCredibility(rules.warGain);
        history->setLastDelta(rules.warGain);
        consumeAction();
        return;
    }
    string runway = makeRunwayName(readLine("Runway: "));
    if (clearForRunway(f, runway)) consumeAction();
}

void GameEngine::actionRerouteFlight() {
    string callsign = readLine("Callsign: ");
    Flight* f = registry->findFlight(callsign);
    if (!isActive(f)) {
        wrongCommand("Flight not found.");
        return;
    }
    string runway = makeRunwayName(readLine("New runway: "));
    int index = graph->getSectorIndex(runway);
    if (index < 0 || !graph->isRunway(index)) {
        wrongCommand("Runway does not exist.");
        return;
    }
    Route route = router->findFastestRoute(f->currentSector, graph->getSectorName(index));
    if (!route.found) {
        wrongCommand(callsign + " cannot reach that runway.");
        return;
    }

//rerouting weather diverted flight
  bool weather = (f->priorityLevel == 7);
    history->pushSnapshot(f, weather ? "Reroute Weather" : "Reroute Flight");
    f->assignedRunway = runway;
    f->moveTimer = 0;
    if (weather) {
        f->priorityLevel = 9;
        f->alertTick = -1;
        emergenciesResolved++;
        resyncDispatch(f);
    }
    history->logCommand("Reroute Flight to " + runway, callsign, tick);
    cout << "CRO: \"" << callsign << ", vector to " << runway << ".\"\n";
    cout << callsign << ": \"Wilco.\"\n";
    consumeAction();
}

void GameEngine::interceptFlight(Flight* f) {
    if (f->priorityLevel == 1) {
        history->pushSnapshot(f, "Intercept War");
        f->status = 5;
        removeFromDispatch(f);
        warCountered++;
        emergenciesResolved++;
        cout << f->callsign << ": \"Tally, breaking off.\" Hostile intercepted.\n";
        changeCredibility(rules.warGain);
        history->setLastDelta(rules.warGain);
    } else {
        history->pushSnapshot(f, "Intercept Hijack");
        f->priorityLevel = 9;
        f->alertTick = -1;
        resyncDispatch(f);
        emergenciesResolved++;
        cout << "Intercept team dispatched. HIJACK on " << f->callsign << " countered.\n";
        changeCredibility(rules.hijackGain);
        history->setLastDelta(rules.hijackGain);
    }
    history->logCommand("Intercept Aircraft", f->callsign, tick);
}

void GameEngine::actionIntercept() {
    string input = readLine("Callsign or sector: ");

    
    Flight* f = registry->findFlight(input);
    if (f != nullptr) {
        if (!isActive(f) || f->priorityLevel > 2) {
            wrongCommand(input + " is not hostile or hijacked.");
            return;
        }
        interceptFlight(f);
        consumeAction();
        return;
    }
    int sector = graph->getSectorIndex(input);
    if (sector < 0) {
        wrongCommand("Flight or sector not found.");
        return;
    }
    string sectorName = graph->getSectorName(sector);
    int handled = 0;
    for (Flight* o = registry->getHead(); o != nullptr; o = o->next) {
        if (isActive(o) && o->priorityLevel <= 2 && o->currentSector == sectorName) {
            interceptFlight(o);
            handled++;
        }
    }
    if (handled == 0) {
        wrongCommand("No hostile or hijacked aircraft in that sector.");
        return;
    }
    consumeAction();
}

void GameEngine::actionEscalatePriority() {
    string callsign = readLine("Callsign: ");
    Flight* f = registry->findFlight(callsign);
    int level = readInt("New priority (5 Fuel, 6 Medical, 7 Weather, 8 Mechanical): ");

    if (!isActive(f) || level < 5 || level > 8 || level >= f->priorityLevel) {
        wrongCommand("Invalid flight or priority (must be more urgent than the current one).");
        return;
    }
    history->pushSnapshot(f, "Escalate Priority");
    f->priorityLevel = level;
    f->alertTick = tick;
    resyncDispatch(f);
    history->logCommand("Escalate Priority to " + intToString(level), callsign, tick);
    cout << callsign << " priority is now " << level << ".\n";
    consumeAction();
}

void GameEngine::actionCounterCyber() {
    string sector = readLine("Sector: ");
    int index = graph->getSectorIndex(sector);
    if (!cyberActive) {
        wrongCommand("There is no active cyber alert.");
        return;
    }
    if (index < 0 || index != graph->getSectorIndex(cyberSector)) {
        wrongCommand("That sector is not under cyber attack.");
        return;
    }

    history->pushCustomSnapshot("Counter Cyber", cyberSector, cyberStart);
    cyberActive = false;
    // enabling corridor , attack has shut down
    if (corridorDisabled) {
        graph->enableCorridor(disabledFrom, disabledTo);
        corridorDisabled = false;
    }
    emergenciesResolved++;
    history->logCommand("Counter Cyber Attack", cyberSector, tick);
    cout << "CRO: \"Counter-cyber protocol engaged on " << cyberSector << ".\"\n";
    changeCredibility(rules.cyberGain);
    history->setLastDelta(rules.cyberGain);
    consumeAction();
}

void GameEngine::actionUndo() {
    string mode = readLine("1 = Undo, 2 = Redo: ");
    if (mode != "1" && mode != "2") {
        wrongCommand("Invalid choice.");
        return;
    }
    bool isUndo = (mode == "1");
    bool done = isUndo ? history->undo() : history->redo();
    if (!done) {
        wrongCommand(isUndo ? "Nothing to undo." : "Nothing to redo.");
        return;
    }

    int direction = isUndo ? -1 : 1;
    string name = history->lastName;
    cout << (isUndo ? "Undid: " : "Redid: ") << name << " (" << history->lastCallsign << ")\n";
    adjustCounters(name, direction);
    if (history->lastDelta != 0) changeCredibility(direction * history->lastDelta);

    if (name == "Counter Cyber") {
        if (isUndo) {
            cyberActive = true;
            cyberSector = history->lastCallsign;
            cyberStart = history->lastAlertTick;
            corridorDisabled = false;
        } else {
            cyberActive = false;
        }
    } else {
        Flight* f = registry->findFlight(history->lastCallsign);
        if (f != nullptr) resyncDispatch(f);
    }

    history->logCommand(isUndo ? "Undo" : "Redo", history->lastCallsign, tick);
    consumeAction();
}

void GameEngine::actionPendingArrivals() {
    dispatcher->displayNormalQueue();
    dispatcher->displayHeap();
    bool any = false;
    for (MissingFlight* m = missingList; m != nullptr; m = m->next) {
        if (!m->resolved) {
            if (!any) cout << "Missing flights:\n";
            any = true;
            cout << "  " << m->flightName << " last seen " << m->lastKnownSector << ", window " << m->tickWindow
                 << ", needs credibility " << m->credThreshold << "\n";
        }
    }
    history->displayHistory(5);
}

void GameEngine::actionBFS() {
    string source = readLine("Source sector (Enter = Control Tower): ");
    if (source == "") source = "Control Tower";
    if (graph->getSectorIndex(source) < 0) {
        wrongCommand("Sector not found.");
        return;
    }
    radar->bfsFrom(source);
    radar->sectorsWithinHops("Control Tower", 2);
    consumeAction();
}

void GameEngine::actionDFS() {
    string source = readLine("Source sector (Enter = Control Tower): ");
    if (source == "") source = "Control Tower";
    if (graph->getSectorIndex(source) < 0) {
        wrongCommand("Sector not found.");
        return;
    }
    radar->dfsFrom(source);
    cout << "Restricted Zone reachable from " << source << ": "
         << (radar->isReachable(source, "Restricted Zone") ? "yes" : "no") << "\n";
    consumeAction();
}

void GameEngine::actionSearchMissing() {
    int unresolved = 0;
    for (MissingFlight* m = missingList; m != nullptr; m = m->next)
        if (!m->resolved) unresolved++;
    if (unresolved == 0) {
        wrongCommand("There are no missing flights.");
        return;
    }
    string name = readLine("Missing flight name: ");
    MissingFlight* target = nullptr;
    for (MissingFlight* m = missingList; m != nullptr; m = m->next)
        if (!m->resolved && m->flightName == name) target = m;
    if (target == nullptr) {
        wrongCommand("Missing flight not found.");
        return;
    }
    if (credibility < target->credThreshold) {
        wrongCommand("Credibility too low. Needs " + intToString(target->credThreshold) + ".");
        return;
    }
    cout << "Last known sector: " << target->lastKnownSector << "\nRunning BFS from Control Tower...\n";

   if (radar->searchMissingFlight(target->lastKnownSector)) {
        target->resolved = true;
        if (graph->getSectorIndex(target->lastKnownSector) == graph->getSectorIndex("Restricted Zone")) {
            cout << "*** " << name << " found inside the Restricted Zone! Hijack-style alarm! ***\n";
            hijacks++;
            failGame("Missing flight " + name + " found in the Restricted Zone");
        } else {
            cout << "Flight " << name << " located.\n";
            missingFound++;
            emergenciesResolved++;
            changeCredibility(rules.missingGain);
        }
    } else {
        cout << "Flight " << name << " could not be located (no path from the tower).\n";
    }
    history->logCommand("Search Missing Flight", name, tick);
    consumeAction();
}

void GameEngine::actionFastestRoute() {
    string source = readLine("Source sector: ");
    string runwayText = readLine("Runway number (Enter = nearest emergency runway): ");
    if (graph->getSectorIndex(source) < 0) {
        wrongCommand("Source sector not found.");
        return;
    }
    Route route;
//if no runway then find nearest
    if (runwayText == "") {
        route = router->findNearestEmergencyRunway(source);
    } else {
        int runway = graph->getSectorIndex(makeRunwayName(runwayText));
        if (runway < 0 || !graph->isRunway(runway)) {
            wrongCommand("Runway does not exist.");
            return;
        }
        route = router->findFastestRoute(source, graph->getSectorName(runway));
    }
    router->printRoute(route);
    consumeAction();
}

void GameEngine::actionMST() {
    mst->computeMST();
    mst->displayMST();
    mst->verifyConnectivity();
    consumeAction();
}
