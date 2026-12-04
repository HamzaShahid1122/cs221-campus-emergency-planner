
#ifndef STRUCTURES_H
#define STRUCTURES_H

#include <string>


const int INF = 1000000000;          
const int MAX_PATH = 64;             
const double WALK_SPEED = 80.0;      
const int MISMATCH_PENALTY = 300;    


enum Status     { OPEN, CONGESTED, BLOCKED, HAZARDOUS };
enum Mode       { EVACUEE, RESCUE };
enum LocType    { BUILDING, GATE, SHELTER, JUNCTION };
enum IncType    { FIRE, MEDICAL, STRUCTURAL, GAS };
enum ResType    { AMBULANCE, FIRE_TRUCK, RESCUE_TEAM };
enum IncState   { WAITING, ASSIGNED, COMPLETED, NO_ROUTE };
enum ActionType { ACT_EDGE_STATUS, ACT_CAPACITY, ACT_SAFETY };

// Records
struct Edge {
    bool exists;
    int dist;
    int cap;
    Status status;
};

struct Location {
    int id;
    std::string name;
    LocType type;
    int population;
    bool affected;
    int evacuated;
};

struct Shelter {
    int loc;        
    int capacity;
    int occupancy;
    bool safe;
};

struct Incident {
    int id;
    int loc;        
    IncType type;
    int severity;   
    int people;     
    int time;       
    IncState state;
    int resource;   
};

struct Resource {
    int id;
    std::string name;
    ResType type;
    int loc;        
    bool available;
    int task;       
};

struct Allocation {
    int id;
    int building;
    int shelter;
    int people;
    int cost;
    int path[MAX_PATH];
    int pathLen;
};

struct LogEntry {
    int id;
    int time;
    std::string text;
};

struct Action {
    ActionType type;
    int a, b;
    int oldValue;
};

inline std::string statusName(Status s) {
    switch (s) {
        case OPEN:      return "OPEN";
        case CONGESTED: return "CONGESTED";
        case BLOCKED:   return "BLOCKED";
        case HAZARDOUS: return "HAZARDOUS";
        default:        return "UNKNOWN";
    }
}

inline std::string incTypeName(IncType t) {
    switch (t) {
        case FIRE:       return "FIRE";
        case MEDICAL:    return "MEDICAL";
        case STRUCTURAL: return "STRUCTURAL";
        case GAS:        return "GAS";
        default:         return "UNKNOWN";
    }
}

inline std::string resTypeName(ResType r) {
    switch (r) {
        case AMBULANCE:   return "AMBULANCE";
        case FIRE_TRUCK:  return "FIRE_TRUCK";
        case RESCUE_TEAM: return "RESCUE_TEAM";
        default:          return "UNKNOWN";
    }
}

inline ResType preferredUnit(IncType t) {
    switch (t) {
        case MEDICAL:    return AMBULANCE;
        case STRUCTURAL: return RESCUE_TEAM;
        case FIRE:
        case GAS:
        default:         return FIRE_TRUCK;
    }
}

#endif
