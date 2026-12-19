#include <iostream>
#include <string>
#include <limits>

#include "Planner.h"
#include "Dataset.h"
#include "Scenarios.h"
#include "benchmark.h"

using namespace std;

/*
  MAIN

  Three ways to run it:
      ./planner           the menu
      ./planner --demo    a scripted run of the test scenarios
      ./planner --test    the automatic tests, with PASS or FAIL
      ./planner --bench   the performance tables

  Every number the user types goes through readInt(), so a letter or
  an out of range value is refused instead of corrupting anything.
*/

// Reads one whole number between lo and hi. Keeps asking until it gets
// one. Non-numbers are cleared out of cin, or the next read would fail
// forever on the same bad characters.
int readInt(const string &prompt, int lo, int hi)
{
	while (true)
	{
		cout<<prompt;
		
		int x = 0;
		cin>>x;
		
		if (cin.fail())
		{
			cin.clear();
			cin.ignore(numeric_limits<streamsize>::max(), '\n');
			cout<<"  > That is not a number. Try again.\n";
			continue;
		}
		
		if (x < lo || x > hi)
		{
			cout<<"  > Enter a value between "<<lo<<" and "<<hi<<".\n";
			continue;
		}
		
		return x;
	}
}

void showMenu()
{
	cout<<"\n==================== CAMPUS EMERGENCY PLANNER ====================\n";
	cout<<"   1  Make the evacuation plan        9  Revise an incident\n";
	cout<<"   2  Evacuation assignments         10  Dispatch the next task\n";
	cout<<"   3  Unserved people                11  Dispatch everything\n";
	cout<<"   4  Shelter utilisation            12  Assign a unit by hand\n";
	cout<<"   5  Road bottlenecks               13  Complete a task\n";
	cout<<"   6  Ranked risk zones              14  Change a road status\n";
	cout<<"   7  Rescue units                   15  Change shelter capacity\n";
	cout<<"   8  All incidents                  16  Change shelter safety\n";
	cout<<"  17  Undo the last change           20  Show the priority queue\n";
	cout<<"  18  Event log                      21  Show the AVL trees\n";
	cout<<"  19  Register a new incident        22  Find a location by ID\n";
	cout<<"  23  Route analysis (BFS+DFS)     25  Routes from a building\n";
	cout<<"  24  BFS visiting order            0  Quit\n";
	cout<<"==================================================================\n";
}

// One scripted run through the scenarios the statement asks for
void runDemo(Planner &p)
{
	cout<<"\n########## 1. THE STARTING SITUATION ##########\n";
	p.showHeap();
	p.reportIncidents();
	
	cout<<"\n########## 2. DISPATCH BY PRIORITY ##########\n";
	p.dispatchAll();
	p.reportResources();
	
	cout<<"\n########## 3. A REPORT CHANGES WHILE WE RUN ##########\n";
	p.reviseIncident(510, 5, 300);
	p.showHeap();
	
	cout<<"\n########## 4. REACHABLE SHELTERS AND CUT OFF ZONES ##########\n";
	p.routeAnalysis();
	p.showBFSOrder(304);
	p.showRoutes(307);
	
	cout<<"\n########## 5. THE EVACUATION PLAN ##########\n";
	p.planEvacuation();
	p.reportShelters();
	p.reportUnserved();
	
	cout<<"\n########## 6. THE BIGGEST SHELTER BECOMES UNSAFE ##########\n";
	p.setShelterSafety(202, false);
	p.reportShelters();
	p.reportUnserved();
	
	cout<<"\n########## 7. UNDO PUTS IT BACK ##########\n";
	p.undoLast();
	p.reportShelters();
	
	cout<<"\n########## 8. A BUILDING IS CUT OFF ##########\n";
	p.setRoadStatus(307, 404, BLOCKED);
	p.setRoadStatus(307, 408, BLOCKED);
	p.routeAnalysis();
	p.reportRiskZones();
	p.reportUnserved();
	
	cout<<"\n########## 9. BOTH ROADS REOPEN (LIFO) ##########\n";
	p.undoLast();
	p.undoLast();
	
	cout<<"\n########## 10. BOTTLENECKS AND THE STRUCTURES ##########\n";
	p.reportBottlenecks();
	p.showTrees();
	p.findLocation(304);
	
	cout<<"\n########## 11. NOTHING IS CORRUPTED ##########\n";
	cout<<"  heap property holds      : "<<(p.heapValid() ? "YES" : "NO")<<"\n";
	cout<<"  both AVL trees valid     : "<<(p.treesValid() ? "YES" : "NO")<<"\n";
	cout<<"  unit and task agree      : "<<(p.resourcesConsistent() ? "YES" : "NO")<<"\n";
	cout<<"  no shelter over capacity : "<<(p.overAllocated() ? "NO" : "YES")<<"\n";
}

void runMenu(Planner &p)
{
	while (true)
	{
		showMenu();
		
		int option = readInt("  Select an option: ", 0, 25);
		
		p.tick(1);                   // one simulated minute per action
		
		if (option == 0)
		{
			cout<<"  Bye.\n";
			return;
		}
		
		switch (option)
		{
			case 1:  p.planEvacuation();    break;
			case 2:  p.reportAssignments(); break;
			case 3:  p.reportUnserved();    break;
			case 4:  p.reportShelters();    break;
			case 5:  p.reportBottlenecks(); break;
			case 6:  p.reportRiskZones();   break;
			case 7:  p.reportResources();   break;
			case 8:  p.reportIncidents();   break;
			
			case 9:
				{
					int id = readInt("  Incident ID: ", 1, 99999);
					int sev = readInt("  New severity (1-5): ", 1, 5);
					int ppl = readInt("  New affected people: ", 0, 100000);
					p.reviseIncident(id, sev, ppl);
				}
				break;
			
			case 10: p.dispatchNext(); break;
			case 11: p.dispatchAll();  break;
			
			case 12:
				{
					int id = readInt("  Incident ID: ", 1, 99999);
					int unit = readInt("  Unit ID: ", 1, 999);
					p.manualAssign(id, unit);
				}
				break;
			
			case 13: p.completeTask(readInt("  Incident ID: ", 1, 99999)); break;
			
			case 14:
				{
					int a = readInt("  First location ID: ", 1, 99999);
					int b = readInt("  Second location ID: ", 1, 99999);
					cout<<"  0 OPEN, 1 CONGESTED, 2 BLOCKED, 3 HAZARDOUS\n";
					int s = readInt("  New status: ", 0, 3);
					p.setRoadStatus(a, b, (Status)s);
				}
				break;
			
			case 15:
				{
					int id = readInt("  Shelter location ID: ", 1, 99999);
					int cap = readInt("  New capacity: ", 0, 100000);
					p.setShelterCapacity(id, cap);
				}
				break;
			
			case 16:
				{
					int id = readInt("  Shelter location ID: ", 1, 99999);
					int safe = readInt("  1 safe, 0 unsafe: ", 0, 1);
					p.setShelterSafety(id, safe == 1);
				}
				break;
			
			case 17: p.undoLast();  break;
			case 18: p.reportLog(); break;
			
			case 19:
				{
					int id = readInt("  New incident ID: ", 1, 99999);
					int loc = readInt("  Location ID: ", 1, 99999);
					cout<<"  0 FIRE, 1 MEDICAL, 2 STRUCTURAL, 3 GAS\n";
					int t = readInt("  Type: ", 0, 3);
					int sev = readInt("  Severity (1-5): ", 1, 5);
					int ppl = readInt("  Affected people: ", 0, 100000);
					p.registerIncident(id, loc, (IncType)t, sev, ppl);
				}
				break;
			
			case 20: p.showHeap();  break;
			case 21: p.showTrees(); break;
			case 22: p.findLocation(readInt("  Location ID: ", 1, 99999)); break;
			
			case 23: p.routeAnalysis(); break;
			case 24: p.showBFSOrder(readInt("  Start location ID: ", 1, 99999)); break;
			case 25: p.showRoutes(readInt("  Building ID: ", 1, 99999)); break;
			
			default: break;
		}
	}
}

int main(int argc, char *argv[])
{
	string mode = argc > 1 ? argv[1] : "";
	
	if (mode == "--test")
	{
		return runAllTests();
	}
	
	if (mode == "--bench")
	{
		runBenchmark();
		return 0;
	}
	
	Planner p;
	
	cout<<"Loading the campus...\n";
	loadCampus(p);
	
	cout<<"  "<<p.locationCount()<<" locations, "<<p.roadCount()<<" roads, "
	    <<p.shelterCount()<<" shelters, "<<p.resourceCount()<<" rescue units, "
	    <<p.incidentCount()<<" incidents\n";
	
	if (mode == "--demo")
	{
		p.setVerbosePlan(false);
		runDemo(p);
		return 0;
	}
	
	runMenu(p);
	
	return 0;
}
