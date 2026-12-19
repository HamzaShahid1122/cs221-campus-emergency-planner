#ifndef DATASET_H
#define DATASET_H

#include "Planner.h"

using namespace std;

/*
  DATASET

  The campus dataset. The statement asks for at least 20 locations,
  30 connections, 5 shelters, 5 rescue units and 10 incidents.
  We have 24 locations, 36 roads, 5 shelters, 5 units, 12 incidents.

  Change these names and numbers to your own university before you
  submit, and re-run the tests.
*/

// 24 locations: 8 buildings, 3 gates, 5 shelters, 8 junctions
inline void loadLocations(Planner &p)
{
	p.addLocation(301, "CS Dept",        BUILDING, 320);
	p.addLocation(302, "EE Dept",        BUILDING, 280);
	p.addLocation(303, "ME Dept",        BUILDING, 240);
	p.addLocation(304, "Library",        BUILDING, 400);
	p.addLocation(305, "Admin Block",    BUILDING, 150);
	p.addLocation(306, "Chemistry Lab",  BUILDING, 120);
	p.addLocation(307, "Workshop",       BUILDING,  90);
	p.addLocation(308, "Boys Hostel",    BUILDING, 360);
	
	p.addLocation(101, "Main Gate",      GATE, 0);
	p.addLocation(102, "North Gate",     GATE, 0);
	p.addLocation(103, "East Gate",      GATE, 0);
	
	p.addLocation(201, "Central Lawn",   SHELTER, 0);
	p.addLocation(202, "Football Field", SHELTER, 0);
	p.addLocation(203, "Sports Ground",  SHELTER, 0);
	p.addLocation(204, "Parking Lot",    SHELTER, 0);
	p.addLocation(205, "Courtyard",      SHELTER, 0);
	
	p.addLocation(401, "Junction A",     JUNCTION, 0);
	p.addLocation(402, "Junction B",     JUNCTION, 0);
	p.addLocation(403, "Junction C",     JUNCTION, 0);
	p.addLocation(404, "Junction D",     JUNCTION, 0);
	p.addLocation(405, "Junction E",     JUNCTION, 0);
	p.addLocation(406, "Junction F",     JUNCTION, 0);
	p.addLocation(407, "Junction G",     JUNCTION, 0);
	p.addLocation(408, "Junction H",     JUNCTION, 0);
}

// 36 roads. Numbers are metres, then people per minute.
inline void loadRoads(Planner &p)
{
	// buildings to their nearest junction
	p.addRoad(301, 401, 100, 60);  p.addRoad(302, 401, 120, 60);
	p.addRoad(303, 402,  90, 50);  p.addRoad(304, 402, 110, 70);
	p.addRoad(305, 403,  80, 40);  p.addRoad(306, 403, 140, 40);
	p.addRoad(307, 404, 200, 30);  p.addRoad(308, 405, 130, 80);
	
	// the ring of junctions
	p.addRoad(401, 402, 150, 90);  p.addRoad(402, 403, 120, 90);
	p.addRoad(403, 404, 180, 50);  p.addRoad(404, 405, 160, 50);
	p.addRoad(405, 406, 110, 70);  p.addRoad(406, 407,  95, 70);
	p.addRoad(407, 408, 105, 70);  p.addRoad(408, 401, 170, 60);
	
	// junctions to shelters
	p.addRoad(401, 201, 120, 80);  p.addRoad(402, 202,  90, 80);
	p.addRoad(403, 203, 140, 70);  p.addRoad(404, 204, 100, 60);
	p.addRoad(405, 205, 150, 60);  p.addRoad(406, 201, 130, 60);
	p.addRoad(407, 202, 125, 60);  p.addRoad(408, 203, 115, 60);
	
	// gates
	p.addRoad(101, 401, 200, 50);  p.addRoad(102, 405, 210, 50);
	p.addRoad(103, 403, 190, 50);
	
	// extra links, so most buildings have more than one way out
	p.addRoad(301, 402, 220, 40);  p.addRoad(304, 403, 160, 40);
	p.addRoad(308, 406, 175, 40);  p.addRoad(201, 202, 240, 50);
	p.addRoad(203, 204, 230, 50);  p.addRoad(302, 408, 185, 40);
	p.addRoad(305, 407, 165, 40);  p.addRoad(306, 404, 155, 40);
	p.addRoad(307, 408, 145, 40);
}

// 5 shelters, 1800 places in total against 1960 people in the
// buildings, so a full evacuation cannot place everyone. That is on
// purpose: it is what makes the UNSERVED report say something.
inline void loadShelters(Planner &p)
{
	p.addShelter(201, 300);
	p.addShelter(202, 500);
	p.addShelter(203, 400);
	p.addShelter(204, 250);
	p.addShelter(205, 350);
}

// 5 units: 2 ambulances, 2 fire trucks, 1 rescue team
inline void loadResources(Planner &p)
{
	p.addResource(1, "Ambulance-1",  AMBULANCE,   101);
	p.addResource(2, "Ambulance-2",  AMBULANCE,   102);
	p.addResource(3, "FireTruck-1",  FIRE_TRUCK,  103);
	p.addResource(4, "FireTruck-2",  FIRE_TRUCK,  401);
	p.addResource(5, "RescueTeam-1", RESCUE_TEAM, 404);
}

// 12 incidents. queueIt is false, so they are only stored, then
// rebuildQueue() turns the whole batch into a heap in one O(n) pass.
inline void loadIncidents(Planner &p)
{
	p.registerIncident(501, 301, FIRE,       5,  40, false); p.tick(1);
	p.registerIncident(502, 302, GAS,        4,  25, false); p.tick(1);
	p.registerIncident(503, 303, MEDICAL,    3,   5, false); p.tick(1);
	p.registerIncident(504, 304, STRUCTURAL, 4,  80, false); p.tick(1);
	p.registerIncident(505, 305, MEDICAL,    2,   1, false); p.tick(1);
	p.registerIncident(506, 306, FIRE,       5, 120, false); p.tick(1);
	p.registerIncident(507, 307, STRUCTURAL, 3,   6, false); p.tick(1);
	p.registerIncident(508, 308, FIRE,       3,  50, false); p.tick(1);
	p.registerIncident(509, 307, STRUCTURAL, 4, 200, false); p.tick(1);
	p.registerIncident(510, 301, MEDICAL,    1,   2, false); p.tick(1);
	p.registerIncident(511, 304, STRUCTURAL, 2,  30, false); p.tick(1);
	p.registerIncident(512, 305, MEDICAL,    2,  15, false); p.tick(1);
	
	p.rebuildQueue();
}

// The whole campus in one call
inline void loadCampus(Planner &p)
{
	loadLocations(p);
	p.initNetwork();              // the matrix is made once, after the locations
	loadRoads(p);
	loadShelters(p);
	loadResources(p);
	p.setAllAffected(true);       // full emergency: every building evacuates
	loadIncidents(p);
}

#endif
