#ifndef GAMEENGINE_H
#define GAMEENGINE_H
#include "Common.h"
#include "Registration.h"
#include "EmergencyLanding.h"
#include "CommandHistory.h"
#include "LeaderBoard.h"
#include "BSTflight.h"
#include "AVLflight.h"
#include "SpaceGraph.h"
#include "RadarSweep.h"
#include "RouteFinder.h"
#include "RadarMST.h"

struct GameRules {
    int maxTicks;
    int startingCred;
    int wrongCommandPenalty;
    int failedHijackPenalty;
    int failedCyberPenalty;
    int nonEmergencyRunwayPenalty;
    int crashPenalty;
    int hijackGain;
    int cyberGain;
    int warGain;
    int missingGain;
    int landingGain;
};

class GameEngine {
private:
    Registration* registry;
    EmergencyLanding* dispatcher;
    CommandHistory* history;
    BSTflight* bst;
    AVLflight* avl;
    SpaceGraph* graph;
    RadarSweep* radar;
    RouteFinder* router;
    RadarMST* mst;
    LeaderBoard* leaderboard;

    GameRules rules;
    ScenarioEvent events[MAX_EVENTS];
    int eventCount;
    MissingFlight* missingList;

    string croName;
    int credibility;
    int tick;
    int actionsLeft;
    int flightsLanded;
    int emergenciesResolved;
    int crashes, hijacks, breaches;
    int missingFound, warCountered;
    int nextSpawnTick;

    bool cyberActive;
    string cyberSector;
    int cyberStart;
    bool corridorDisabled;
    int disabledFrom, disabledTo;

    bool gameOver;
    bool playerWon;
    bool turnEnded;
    bool inputClosed;
    string failureCause;

    // setup

    void createModules();
    void destroyModules();
    void setDefaultRules();
    void loadRules();
    bool loadAllFiles();
    bool printFile(const string& filename);
    void showAbout();
    void showRules();
    void resetGameState();

    // input and output helpers

    string readLine(const string& prompt);
    int    readInt(const string& prompt);
    void   printBorder();
    void   printBoxLine(const string& text);
    string makeRunwayName(const string& text);
    bool   isActive(Flight* f);

    // dispatch helpers
    void   addToDispatch(Flight* f);
    void   removeFromDispatch(Flight* f);
    void   resyncDispatch(Flight* f);
    void   registerFlight(Flight* f);
    Flight* createRandomFlight(const string& callsign, int priority);
    Flight* pickRandomNormalFlight();

    // events

    void spawnScheduledEvents();
    void handleEvent(const ScenarioEvent& e);
    void startEmergency(Flight* f, int level);
    void startWar(Flight* f);
    void startCyber(const string& sector);
    void spawnMissing(const string& name);
    void spawnRandomFlight();

    // simulation
    void advanceFlights();
    bool moveFlight(Flight* f);
    void checkEscalations();
    void handleMissingFlights();
    void displayState();
    void endTurn();

    // credibility and result

    int  penaltyAmount(int base);
    void changeCredibility(int amount);
    void wrongCommand(const string& reason);
    void failGame(const string& cause);
    void showResultBox();
    void finishGame();
    void landFlight(Flight* f);
    void crashFlight(Flight* f);
    bool clearForRunway(Flight* f, const string& runwayName);
    void adjustCounters(const string& commandName, int direction);

    // menu actions
    void actionRegisterAircraft();
    void actionRegisterCrew();
    void actionSearchFlight();
    void actionAddNormalArrival();
    void actionAddEmergencyArrival();
    void actionProcessNextLanding();
    void actionClearFlight();
    void actionRerouteFlight();
    void actionIntercept();
    void actionEscalatePriority();
    void actionCounterCyber();
    void actionUndo();
    void actionPendingArrivals();
    void actionBFS();
    void actionDFS();
    void actionSearchMissing();
    void actionFastestRoute();
    void actionMST();
    void consumeAction();
    void interceptFlight(Flight* f);

public:
    GameEngine();
    ~GameEngine();

    void mainMenu();
    void newGame();
    void runGameLoop();
    void showGameMenu();
    void processChoice(int choice);
};

#endif
