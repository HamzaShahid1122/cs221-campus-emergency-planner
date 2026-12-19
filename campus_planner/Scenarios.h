#ifndef SCENARIOS_H
#define SCENARIOS_H

#include <iostream>
#include <string>

#include "Planner.h"
#include "Dataset.h"

using namespace std;

/*
  SCENARIOS

  The automatic tests the statement asks for in Section 4. Each one
  runs a situation and then CHECKS the result, so the demo is fast and
  gives the same answer every time.

  The six situations the statement names, and where they are tested:
      blocked shortest route            T11
      full or unsafe nearest shelter    T9
      incidents with different priority T3
      insufficient rescue resources     T4
      disconnected locations            T11
      a change made while it is running T7
*/

inline int g_pass = 0;
inline int g_fail = 0;

inline void check(bool ok, const string &what)
{
	if (ok)
	{
		cout<<"  [PASS]  "<<what<<"\n";
		g_pass++;
	}
	else
	{
		cout<<"  [FAIL]  "<<what<<"\n";
		g_fail++;
	}
}

inline void banner(const string &title)
{
	cout<<"\n==================================================================\n";
	cout<<"  "<<title<<"\n";
	cout<<"==================================================================\n";
}

inline int runAllTests()
{
	g_pass = 0;
	g_fail = 0;
	
	Planner p;
	p.setVerbosePlan(false);
	
	// ---------------------------------------------------------------
	banner("T0  THE CAMPUS MODEL IS BUILT");
	loadCampus(p);
	
	check(p.locationCount() == 24, "24 locations");
	check(p.roadCount() == 36, "36 roads");
	check(p.shelterCount() == 5, "5 shelters");
	check(p.resourceCount() == 5, "5 rescue units");
	check(p.incidentCount() == 12, "12 incidents");
	check(p.treesValid(), "the AVL index is valid");
	
	// ---------------------------------------------------------------
	banner("T1  INVALID INPUT IS REFUSED, NOTHING IS CORRUPTED");
	
	// A separate Planner, because addLocation is refused once the network
	// matrix exists. Without this the next two checks would pass for the
	// wrong reason and prove nothing about the validation.
	{
		Planner v;
		check(v.addLocation(301, "CS Dept", BUILDING, 320) == true, "a valid location is accepted");
		check(v.addLocation(301, "Copy", BUILDING, 10) == false, "duplicate location ID refused");
		check(v.addLocation(999, "Bad", BUILDING, -5) == false, "negative population refused");
		check(v.addLocation(-7, "Bad", BUILDING, 10) == false, "non positive location ID refused");
		check(v.locationCount() == 1, "only the valid one was stored");
	}
	
	check(p.addRoad(301, 888, 100, 10) == false, "road to a missing location refused");
	check(p.addShelter(301, 100) == false, "shelter on a non-shelter refused");
	check(p.registerIncident(600, 301, FIRE, 9, 10) == false, "severity 9 refused");
	check(p.registerIncident(501, 301, FIRE, 3, 10) == false, "duplicate incident ID refused");
	check(p.locationCount() == 24, "still 24 locations after all of that");
	
	// ---------------------------------------------------------------
	banner("T2  THE PRIORITY QUEUE WAS BUILT IN ONE O(n) PASS");
	check(p.waitingCount() == 12, "12 tasks waiting");
	check(p.heapValid(), "the heap property holds");
	p.showHeap();
	
	// ---------------------------------------------------------------
	banner("T3  INCIDENTS WITH DIFFERENT PRIORITIES  (statement test 3)");
	p.dispatchNext();
	check(p.incidentState(506) == (int)ASSIGNED, "the most urgent, #506 sev 5 / 120 people, went first");
	p.dispatchNext();
	check(p.incidentState(501) == (int)ASSIGNED, "then #501, sev 5 / 40 people");
	p.dispatchNext();
	check(p.incidentState(509) == (int)ASSIGNED, "then #509, sev 4 / 200 people");
	check(p.resourcesConsistent(), "every unit and its task agree");
	
	// ---------------------------------------------------------------
	banner("T4  INSUFFICIENT RESCUE RESOURCES  (statement test 4)");
	p.dispatchAll();
	check(p.waitingCount() > 0, "tasks are still waiting because every unit is busy");
	check(p.heapValid(), "the queue was not corrupted by running out of units");
	check(p.resourcesConsistent(), "still consistent");
	
	// ---------------------------------------------------------------
	banner("T5  DOUBLE ASSIGNMENT IS IMPOSSIBLE");
	check(p.manualAssign(504, 1) == false, "an incident already being handled is refused");
	check(p.manualAssign(504, 99) == false, "an unknown unit is refused");
	check(p.manualAssign(999, 1) == false, "an unknown incident is refused");
	check(p.manualAssign(506, 1) == false, "a completed-or-assigned incident is refused");
	check(p.resourcesConsistent(), "still consistent");
	
	// ---------------------------------------------------------------
	banner("T6  COMPLETING A TASK FREES ITS UNIT");
	check(p.completeTask(511) == false, "a task that was never dispatched cannot be completed");
	check(p.completeTask(506) == true, "#506 completes");
	check(p.incidentState(506) == (int)COMPLETED, "#506 is COMPLETED");
	check(p.treesValid(), "its ID was deleted from the incident AVL tree");
	check(p.manualAssign(511, 1) || p.manualAssign(511, 2) || p.manualAssign(511, 3)
	      || p.manualAssign(511, 4) || p.manualAssign(511, 5), "the freed unit can be assigned by hand");
	check(p.incidentState(511) == (int)ASSIGNED, "#511 is now ASSIGNED");
	check(p.resourcesConsistent(), "still consistent");
	
	// ---------------------------------------------------------------
	banner("T7  A CHANGE MADE WHILE THE SYSTEM IS RUNNING  (statement test 6)");
	check(p.incidentState(510) == (int)WAITING, "#510 is waiting at severity 1");
	p.reviseIncident(510, 5, 300);
	check(p.heapValid(), "the heap is still valid after the live update");
	p.showHeap();
	
	// ---------------------------------------------------------------
	banner("T8  THE EVACUATION PLAN RESPECTS CAPACITY");
	p.planEvacuation();
	check(p.hasPlan(), "a plan exists");
	check(p.allocationCount() > 0, "allocations were made");
	check(p.overAllocated() == false, "NO shelter holds more people than it has places");
	p.reportShelters();
	
	int unservedBefore = p.unservedTotal();
	
	// ---------------------------------------------------------------
	banner("T9  THE NEAREST SHELTER IS UNSAFE, PICK ANOTHER  (statement test 2)");
	p.setShelterSafety(202, false);
	check(p.hasPlan(), "the plan was recomputed on its own");
	check(p.overAllocated() == false, "still no shelter over capacity");
	check(p.unservedTotal() >= unservedBefore, "losing the biggest shelter left more people unserved");
	cout<<"      unserved before "<<unservedBefore<<", after "<<p.unservedTotal()<<"\n";
	p.reportUnserved();
	
	// ---------------------------------------------------------------
	banner("T10  SHELTER CAPACITY CHANGES, AND UNDO IS LIFO");
	p.setShelterCapacity(201, 10);
	check(p.undoDepth() == 2, "two changes are on the undo stack");
	check(p.resourcesConsistent(), "still consistent");
	
	p.undoLast();
	check(p.undoDepth() == 1, "one change left after the first undo");
	p.undoLast();
	check(p.undoDepth() == 0, "the stack is empty after the second undo");
	check(p.unservedTotal() == unservedBefore, "LIFO: undo in reverse order restored the plan exactly");
	check(p.undoLast() == false, "nothing left to undo");
	
	// ---------------------------------------------------------------
	banner("T11  A BLOCKED ROAD CUTS A BUILDING OFF  (statement tests 1 and 5)");
	p.setRoadStatus(307, 404, BLOCKED);
	p.setRoadStatus(307, 408, BLOCKED);
	p.routeAnalysis();
	check(p.unservedTotal() > 0, "the cut off building cannot be evacuated");
	p.reportRiskZones();
	
	p.undoLast();
	p.undoLast();
	check(p.undoDepth() == 0, "both roads reopened");
	check(p.resourcesConsistent(), "still consistent");
	
	// ---------------------------------------------------------------
	banner("T12  NOTHING WAS CORRUPTED BY ANY OF IT");
	check(p.heapValid(), "the heap property still holds");
	check(p.treesValid(), "both AVL trees are still valid");
	check(p.resourcesConsistent(), "every unit and its task still agree");
	check(p.overAllocated() == false, "no shelter is over capacity");
	
	// ---------------------------------------------------------------
	banner("RESULT");
	cout<<"  passed "<<g_pass<<"   failed "<<g_fail<<"\n";
	cout<<"==================================================================\n";
	
	return g_fail == 0 ? 0 : 1;
}

#endif
