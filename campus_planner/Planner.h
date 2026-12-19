#ifndef PLANNER_H
#define PLANNER_H

#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>

#include "Structures.h"
#include "graph.h"
#include "AVLTree.h"
#include "TaskHeap.h"
#include "linked_list.h"
#include "stack.h"
#include "sorting.h"

using namespace std;

/*
  PLANNER

  This is the whole decision support system. It owns all the data and
  it is the only place where the different structures are connected:

      arrays       -> locations, shelters, resources, incidents
      Graph        -> the campus network (adjacency matrix)
      AVL trees    -> ID to array index, for locations and incidents
      TaskHeap     -> priority queue of the waiting incidents
      LinkedList   -> the evacuation plan and the event log
      Stack        -> undo of the last network or shelter change
      sorting      -> merge sort and quick sort for the reports

  Every public function follows the same four steps:
      validate -> change the data -> keep the related data in step
      -> write what happened into the log.

  One rule that runs through the whole file: the reports never sort
  the real arrays. Every index stored in the AVL trees, in the heap
  and in res[].task points into those arrays, so moving a record
  would break all of them at once. Reports copy what they need into
  small rows, sort the rows, and print those.
*/

/* ==========================================================
   ROWS USED BY THE REPORTS
   ========================================================== */

// A location or shelter line in a report
struct ReportRow
{
	int id;
	int index;         // where the real record lives
	int a, b, c;       // three numbers, meaning depends on the report
	double d;          // one decimal number, same idea
	string name;
};

// One road in the bottleneck report
struct RoadRow
{
	int id;            // packed as u * 1000 + v, only so rows have an id
	int u, v;
	int flow;
	int cap;
	double minutes;
};

/* ==========================================================
   COMPARATORS
   ========================================================== */

bool byIdAsc(const ReportRow &x, const ReportRow &y)
{
	return x.id < y.id;
}

bool byNameAsc(const ReportRow &x, const ReportRow &y)
{
	return x.name < y.name;
}

// a = the number we rank on, biggest first
bool byValueDesc(const ReportRow &x, const ReportRow &y)
{
	if (x.a != y.a)
	{
		return x.a > y.a;
	}
	
	return x.id < y.id;          // same value -> keep a fixed order
}

// a = utilisation percent, biggest first
bool byUtilDesc(const ReportRow &x, const ReportRow &y)
{
	if (x.d != y.d)
	{
		return x.d > y.d;
	}
	
	return x.id < y.id;
}

// a = severity, b = people, c = time. The SAME rule as
// TaskHeap::higher, so the report and the dispatch order agree.
bool byPriorityFirst(const ReportRow &x, const ReportRow &y)
{
	if (x.a != y.a)
	{
		return x.a > y.a;
	}
	
	if (x.b != y.b)
	{
		return x.b > y.b;
	}
	
	return x.c < y.c;
}

// a = travel cost, smallest first
bool byCostAsc(const ReportRow &x, const ReportRow &y)
{
	if (x.a != y.a)
	{
		return x.a < y.a;
	}
	
	return x.id < y.id;
}

bool byMinutesDesc(const RoadRow &x, const RoadRow &y)
{
	if (x.minutes != y.minutes)
	{
		return x.minutes > y.minutes;
	}
	
	return x.id < y.id;
}

int rowKey(const ReportRow &x)
{
	return x.id;
}

/* ==========================================================
   THE PLANNER
   ========================================================== */

class Planner
{
	public:
		static const int MAX_LOC = 64;
		static const int MAX_SH = 16;
		static const int MAX_RES = 16;
		static const int MAX_INC = 128;
		
	private:
		// ---------------- the records ----------------
		Location locs[MAX_LOC];
		int nLoc;
		
		Shelter sh[MAX_SH];
		int nSh;
		
		Resource res[MAX_RES];
		int nRes;
		
		Incident inc[MAX_INC];
		int nInc;
		
		int shelterAt[MAX_LOC];        // location index -> shelter index, or -1
		
		// ---------------- the structures ----------------
		Graph *g;
		int nEdges;
		
		AVLTree locIndex;              // location ID -> index in locs[]
		AVLTree incIndex;              // ACTIVE incident ID -> index in inc[]
		
		TaskHeap heap;                 // the waiting incidents
		
		LinkedList<Allocation> allocs; // the evacuation plan
		LinkedList<LogEntry> events;   // the event log
		
		Stack<Action> undoStack;       // the last network / shelter changes
		
		int nextAllocId;
		int nextLogId;
		int clock;                     // simulated minutes since the start
		bool planned;                  // has an evacuation plan been made?
		bool verbosePlan;              // print every allocation decision?
		
		/* ==========================================================
		   SMALL HELPERS
		   ========================================================== */
		
		// "Library(305)"
		string nm(int loc) const
		{
			if (loc < 0 || loc >= nLoc)
			{
				return "?";
			}
			
			return locs[loc].name + "(" + to_string(locs[loc].id) + ")";
		}
		
		// Adds one line to the event log, and prints it
		void logEvent(const string &text)
		{
			LogEntry e;
			e.id = nextLogId++;
			e.time = clock;
			e.text = text;
			
			events.pushback(e);
			
			cout<<"  [t="<<setw(3)<<clock<<"] "<<text<<"\n";
		}
		
		// Says why something was refused. Invalid input never changes data.
		void reject(const string &why) const
		{
			cout<<"  > REJECTED: "<<why<<"\n";
		}
		
		// ID -> index. Locations and active incidents use the AVL trees,
		// so these are O(log n).
		int locIdx(int id) const
		{
			int v = -1;                  // search leaves it at -1 if not found
			locIndex.search(id, v);
			
			return v;
		}
		
		int incIdx(int id) const
		{
			int v = -1;
			incIndex.search(id, v);
			
			return v;
		}
		
		// Resources use a plain linear search on purpose. There are only
		// 5 to 16 units, so a tree would add complexity and gain nothing.
		int resIdx(int id) const
		{
			for (int r = 0; r < nRes; r++)
			{
				if (res[r].id == id)
				{
					return r;
				}
			}
			
			return -1;
		}
		
		// An incident that was completed is no longer in incIndex, so we
		// look through the array. Used only to reject duplicate IDs.
		int incIdxAny(int id) const
		{
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].id == id)
				{
					return i;
				}
			}
			
			return -1;
		}
		
		int availableCount() const
		{
			int k = 0;
			
			for (int r = 0; r < nRes; r++)
			{
				if (res[r].available)
				{
					k++;
				}
			}
			
			return k;
		}
		
		// "Main Gate(101) -> Junction A(201) -> Library(305)"
		string pathText(const int path[], int len) const
		{
			string s = "";
			
			for (int i = 0; i < len; i++)
			{
				if (i > 0)
				{
					s += " -> ";
				}
				
				s += nm(path[i]);
			}
			
			return s;
		}
		
		/* ==========================================================
		   ANALYSIS HELPERS
		   ========================================================== */
		
		// Flags every location that cannot reach ANY safe shelter. One DFS
		// component scan, then mark the components with no shelter. O(V^2).
		void computeIsolated(bool iso[]) const
		{
			int comp[MAX_LOC];
			int parts = g->components(EVACUEE, comp);
			
			bool hasShelter[MAX_LOC];
			
			for (int c = 0; c < parts; c++)
			{
				hasShelter[c] = false;
			}
			
			for (int s = 0; s < nSh; s++)
			{
				int v = sh[s].loc;
				
				if (sh[s].safe && comp[v] >= 0)
				{
					hasShelter[comp[v]] = true;
				}
			}
			
			for (int v = 0; v < nLoc; v++)
			{
				if (comp[v] < 0)
				{
					iso[v] = true;              // the vertex itself is closed off
				}
				else
				{
					iso[v] = !hasShelter[comp[v]];
				}
			}
		}
		
		// Our own risk formula: sum(severity x people) + population/10 if it
		// must evacuate + 500 if cut off. The 500 lifts a cut off building
		// up the ranking even when few people are in it.
		int riskScore(int loc, const bool iso[]) const
		{
			int s = 0;
			
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].loc == loc && inc[i].state != COMPLETED)
				{
					s += inc[i].severity * inc[i].people;
				}
			}
			
			if (locs[loc].type == BUILDING && locs[loc].affected)
			{
				s += locs[loc].population / 10;
				
				if (iso[loc])
				{
					s += 500;
				}
			}
			
			return s;
		}
		
		// Adds every group to every road on its route. flow / capacity is
		// then the minutes that road needs to clear: the bottleneck.
		void computeFlows(int flow[MAX_LOC][MAX_LOC]) const
		{
			for (int u = 0; u < nLoc; u++)
			{
				for (int v = 0; v < nLoc; v++)
				{
					flow[u][v] = 0;
				}
			}
			
			LinkedList<Allocation>::Node *p = allocs.first();
			
			while (p != NULL)
			{
				const Allocation &a = p->data;
				
				for (int i = 0; i + 1 < a.pathLen; i++)
				{
					int u = a.path[i];
					int v = a.path[i + 1];
					
					flow[u][v] += a.people;
					flow[v][u] += a.people;
				}
				
				p = p->next;
			}
		}
		
		/* ==========================================================
		   KEEPING EVERYTHING IN STEP AFTER A CHANGE
		   ========================================================== */
		
		// Runs after ANY road or shelter change. This is why a change made
		// while the system runs cannot break the records.
		void afterNetworkChange()
		{
			// a road may have reopened, so give the stuck tasks another go
			int k = 0;
			
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].state == NO_ROUTE)
				{
					inc[i].state = WAITING;
					heap.insert(i);
					k++;
				}
			}
			
			if (k > 0)
			{
				ostringstream s;
				s<<k<<" NO_ROUTE incident(s) put back into the priority queue";
				logEvent(s.str());
			}
			
			// can every unit that is already moving still reach its task?
			int dist[MAX_LOC], parent[MAX_LOC];
			int busy = 0, reachable = 0;
			
			for (int r = 0; r < nRes; r++)
			{
				if (res[r].available)
				{
					continue;
				}
				
				busy++;
				
				int i = res[r].task;
				g->dijkstra(inc[i].loc, RESCUE, dist, parent);
				
				if (dist[res[r].loc] >= INF)
				{
					ostringstream s;
					s<<"WARNING: "<<res[r].name<<" can no longer reach incident #"
					 <<inc[i].id<<" - needs manual re-routing";
					logEvent(s.str());
				}
				else
				{
					reachable++;
				}
			}
			
			if (busy > 0)
			{
				ostringstream s;
				s<<reachable<<" of "<<busy<<" busy unit(s) still have a route to their task";
				logEvent(s.str());
			}
			
			// and if a plan exists it has to be built again from scratch
			if (planned)
			{
				logEvent("Network changed -> re-computing the evacuation plan");
				planEvacuation();
			}
		}
		
		// Sets BOTH sides in one place, so they cannot disagree and no unit
		// can end up with two tasks.
		void assign(int i, int r, int travel, const int parent[])
		{
			inc[i].resource = r;
			inc[i].state = ASSIGNED;
			
			res[r].task = i;
			res[r].available = false;
			
			// Dijkstra ran from the INCIDENT, so walking parent[] from the
			// unit already comes out unit -> incident. No stack needed.
			int path[MAX_PATH];
			int len = 0;
			
			for (int v = res[r].loc; v != -1 && len < MAX_PATH; v = parent[v])
			{
				path[len++] = v;
			}
			
			ostringstream s;
			s<<"DISPATCH "<<res[r].name<<" ("<<resTypeName(res[r].type)<<") -> incident #"
			 <<inc[i].id<<" "<<incTypeName(inc[i].type)<<" sev "<<inc[i].severity
			 <<" at "<<nm(inc[i].loc)<<", travel "<<travel<<" m";
			
			if (res[r].type != preferredUnit(inc[i].type))
			{
				s<<" [wrong unit type, but it was the cheapest reachable one]";
			}
			
			logEvent(s.str());
			
			if (len > 1)
			{
				cout<<"           route: "<<pathText(path, len)<<"\n";
			}
		}
		
	public:
		Planner() : locIndex(), incIndex(), heap(inc, MAX_INC)
		{
			nLoc = 0;
			nSh = 0;
			nRes = 0;
			nInc = 0;
			nEdges = 0;
			
			g = NULL;
			
			nextAllocId = 1;
			nextLogId = 1;
			clock = 0;
			planned = false;
			verbosePlan = true;
			
			for (int i = 0; i < MAX_LOC; i++)
			{
				shelterAt[i] = -1;
			}
			
			locIndex.setLabel("locIndex");
			incIndex.setLabel("incIndex");
		}
		
		~Planner()
		{
			delete g;
		}
		
		// No copying: g is a raw pointer and the heap points into inc[].
		Planner(const Planner &) = delete;
		Planner &operator=(const Planner &) = delete;
		
		void setVerbosePlan(bool v)
		{
			verbosePlan = v;
		}
		
		void setVerboseTrees(bool v)
		{
			locIndex.setVerbose(v);
			incIndex.setVerbose(v);
		}
		
		// One simulated minute passes per action. Used as "time received".
		void tick(int minutes)
		{
			if (minutes > 0)
			{
				clock += minutes;
			}
		}
		
		int getClock() const
		{
			return clock;
		}
		
		/* ==========================================================
		   1. BUILDING THE MODEL
		   ========================================================== */
		
		// Everything is checked BEFORE anything is stored, so a bad
		// location can never leave a half written record behind.
		bool addLocation(int id, const string &name, LocType type, int population)
		{
			if (g != NULL)
			{
				reject("the network is already built, locations cannot be added now");
				return false;
			}
			
			if (nLoc >= MAX_LOC)
			{
				reject("too many locations");
				return false;
			}
			
			if (id <= 0)
			{
				reject("a location ID must be positive");
				return false;
			}
			
			if (population < 0)
			{
				reject("population cannot be negative");
				return false;
			}
			
			// the AVL insert fails if the ID is already there
			if (!locIndex.insert(id, nLoc))
			{
				ostringstream s;
				s<<"location ID "<<id<<" already exists";
				reject(s.str());
				return false;
			}
			
			locs[nLoc].id = id;
			locs[nLoc].name = name;
			locs[nLoc].type = type;
			locs[nLoc].population = population;
			locs[nLoc].affected = false;
			locs[nLoc].evacuated = 0;
			
			nLoc++;
			
			return true;
		}
		
		// The matrix is made once, when every location is known
		void initNetwork()
		{
			if (g == NULL)
			{
				g = new Graph(nLoc > 0 ? nLoc : 1);
			}
		}
		
		bool addRoad(int idA, int idB, int dist, int cap)
		{
			if (g == NULL)
			{
				reject("call initNetwork() before adding roads");
				return false;
			}
			
			int a = locIdx(idA);
			int b = locIdx(idB);
			
			if (a < 0 || b < 0)
			{
				reject("one of the two locations does not exist");
				return false;
			}
			
			if (!g->addEdge(a, b, dist, cap))
			{
				reject("the road is invalid or already there");
				return false;
			}
			
			nEdges++;
			
			return true;
		}
		
		bool addShelter(int locId, int capacity)
		{
			int v = locIdx(locId);
			
			if (v < 0)
			{
				reject("that location does not exist");
				return false;
			}
			
			if (locs[v].type != SHELTER)
			{
				reject("that location is not of type SHELTER");
				return false;
			}
			
			if (shelterAt[v] != -1)
			{
				reject("that location is already a shelter");
				return false;
			}
			
			if (nSh >= MAX_SH)
			{
				reject("too many shelters");
				return false;
			}
			
			if (capacity <= 0)
			{
				reject("shelter capacity must be positive");
				return false;
			}
			
			sh[nSh].loc = v;
			sh[nSh].capacity = capacity;
			sh[nSh].occupancy = 0;
			sh[nSh].safe = true;
			
			shelterAt[v] = nSh;
			nSh++;
			
			return true;
		}
		
		bool addResource(int id, const string &name, ResType type, int locId)
		{
			int v = locIdx(locId);
			
			if (v < 0)
			{
				reject("that base location does not exist");
				return false;
			}
			
			if (nRes >= MAX_RES)
			{
				reject("too many rescue units");
				return false;
			}
			
			if (resIdx(id) >= 0)
			{
				reject("that unit ID already exists");
				return false;
			}
			
			res[nRes].id = id;
			res[nRes].name = name;
			res[nRes].type = type;
			res[nRes].loc = v;
			res[nRes].available = true;
			res[nRes].task = -1;
			
			nRes++;
			
			return true;
		}
		
		// Picks the scenario: a few buildings (a drill) or all of them
		bool setAffected(int locId, bool value)
		{
			int v = locIdx(locId);
			
			if (v < 0)
			{
				reject("that location does not exist");
				return false;
			}
			
			locs[v].affected = value;
			
			return true;
		}
		
		void setAllAffected(bool value)
		{
			for (int v = 0; v < nLoc; v++)
			{
				if (locs[v].type == BUILDING)
				{
					locs[v].affected = value;
				}
			}
		}
		
		/* ==========================================================
		   2. SHELTER ALLOCATION        [ Abdullah / Student C ]
		   ========================================================== */
		
		// Greedy allocation. The ORDER is the decision: riskiest building
		// first, nearest safe shelter with room. Every skip is logged, so
		// the plan can say why it passed a closer one. Steps marked below.
		void planEvacuation()
		{
			// ---- step 1: start from nothing, so re-planning is always safe ----
			allocs.clear();
			nextAllocId = 1;
			
			for (int s = 0; s < nSh; s++)
			{
				sh[s].occupancy = 0;
			}
			
			for (int v = 0; v < nLoc; v++)
			{
				locs[v].evacuated = 0;
			}
			
			bool iso[MAX_LOC];
			computeIsolated(iso);
			
			// ---- step 2: riskiest building chooses first (quick sort) ----
			ReportRow order[MAX_LOC];
			int nOrder = 0;
			
			for (int v = 0; v < nLoc; v++)
			{
				if (locs[v].type == BUILDING && locs[v].affected && locs[v].population > 0)
				{
					order[nOrder].id = locs[v].id;
					order[nOrder].index = v;
					order[nOrder].a = riskScore(v, iso);
					order[nOrder].name = locs[v].name;
					nOrder++;
				}
			}
			
			quickSort(order, nOrder, byValueDesc);
			
			cout<<"\n  --- building the evacuation plan for "<<nOrder
			         <<" affected building(s) ---\n";
			
			int totalPlaced = 0;
			int totalLeft = 0;
			
			int dist[MAX_LOC], parent[MAX_LOC];
			
			for (int k = 0; k < nOrder; k++)
			{
				int b = order[k].index;
				int remaining = locs[b].population;
				
				g->dijkstra(b, EVACUEE, dist, parent);
				
				// ---- step 3: shelters it can reach, cheapest first
				//              (one Dijkstra, then merge sort) ----
				ReportRow cand[MAX_SH];
				int nCand = 0;
				
				for (int s = 0; s < nSh; s++)
				{
					int v = sh[s].loc;
					
					if (dist[v] < INF)
					{
						cand[nCand].id = locs[v].id;
						cand[nCand].index = s;
						cand[nCand].a = dist[v];
						cand[nCand].name = locs[v].name;
						nCand++;
					}
				}
				
				mergeSort(cand, nCand, byCostAsc);
				
				if (nCand == 0)
				{
					ostringstream m;
					m<<"UNSERVED: "<<nm(b)<<" - "<<remaining
					 <<" people, no shelter can be reached at all (zone is cut off)";
					logEvent(m.str());
					totalLeft += remaining;
					continue;
				}
				
				// ---- step 4: nearest one that is safe and not full ----
				for (int c = 0; c < nCand && remaining > 0; c++)
				{
					int s = cand[c].index;
					int v = sh[s].loc;
					
					if (!sh[s].safe)
					{
						if (verbosePlan)
						{
							cout<<"      "<<nm(b)<<": skipping "<<nm(v)
							         <<" at "<<cand[c].a<<" m, it is marked UNSAFE\n";
						}
						
						continue;
					}
					
					int free = sh[s].capacity - sh[s].occupancy;
					
					if (free <= 0)
					{
						if (verbosePlan)
						{
							cout<<"      "<<nm(b)<<": skipping "<<nm(v)
							         <<" at "<<cand[c].a<<" m, it is FULL ("
							         <<sh[s].occupancy<<"/"<<sh[s].capacity<<")\n";
						}
						
						continue;
					}
					
					int place = remaining;
					
					if (place > free)
					{
						place = free;
					}
					
					Allocation a;
					a.id = nextAllocId++;
					a.building = b;
					a.shelter = s;
					a.people = place;
					a.cost = cand[c].a;
					a.pathLen = g->buildpath(b, v, parent, a.path, MAX_PATH);
					
					allocs.pushback(a);
					
					sh[s].occupancy += place;
					locs[b].evacuated += place;
					remaining -= place;
					totalPlaced += place;
					
					if (verbosePlan)
					{
						cout<<"      "<<nm(b)<<": "<<place<<" people -> "<<nm(v)
						         <<"  cost "<<a.cost<<" m, about "
						         <<fixed<<setprecision(1)
						         <<(a.cost / WALK_SPEED)<<" min walk\n";
					}
				}
				
				// ---- step 5: whoever is left over is UNSERVED, with a reason ----
				if (remaining > 0)
				{
					ostringstream m;
					m<<"UNSERVED: "<<nm(b)<<" - "<<remaining
					 <<" people left, every reachable shelter is full or unsafe";
					logEvent(m.str());
					totalLeft += remaining;
				}
			}
			
			planned = true;
			
			ostringstream m;
			m<<"Evacuation plan ready: "<<totalPlaced<<" people placed, "
			 <<totalLeft<<" unserved, "<<allocs.size()<<" allocation record(s)";
			logEvent(m.str());
		}
		
		// Gives the places back. Occupancy and evacuated are undone
		// together, so they cannot drift apart.
		bool cancelAllocation(int allocId)
		{
			Allocation *a = allocs.findbyid(allocId);
			
			if (a == NULL)
			{
				reject("no allocation with that ID");
				return false;
			}
			
			int s = a->shelter;
			int b = a->building;
			int people = a->people;
			
			sh[s].occupancy -= people;
			locs[b].evacuated -= people;
			
			ostringstream m;
			m<<"Allocation #"<<allocId<<" cancelled: "<<people<<" people from "<<nm(b)
			 <<" are no longer going to "<<nm(sh[s].loc);
			logEvent(m.str());
			
			allocs.removebyid(allocId);
			
			return true;
		}
		
		// Changes how many people one allocation moves. The shelter must
		// have room for the extra people, otherwise nothing changes.
		bool reviseAllocation(int allocId, int newPeople)
		{
			Allocation *a = allocs.findbyid(allocId);
			
			if (a == NULL)
			{
				reject("no allocation with that ID");
				return false;
			}
			
			if (newPeople < 0)
			{
				reject("the number of people cannot be negative");
				return false;
			}
			
			int s = a->shelter;
			int b = a->building;
			int diff = newPeople - a->people;
			
			if (diff > 0 && sh[s].occupancy + diff > sh[s].capacity)
			{
				ostringstream m;
				m<<"shelter "<<nm(sh[s].loc)<<" only has "
				 <<(sh[s].capacity - sh[s].occupancy)<<" free place(s)";
				reject(m.str());
				return false;
			}
			
			if (locs[b].evacuated + diff > locs[b].population)
			{
				reject("that would evacuate more people than the building holds");
				return false;
			}
			
			sh[s].occupancy += diff;
			locs[b].evacuated += diff;
			
			ostringstream m;
			m<<"Allocation #"<<allocId<<" revised: "<<a->people<<" -> "<<newPeople
			 <<" people from "<<nm(b)<<" to "<<nm(sh[s].loc);
			logEvent(m.str());
			
			a->people = newPeople;
			
			if (newPeople == 0)
			{
				allocs.removebyid(allocId);
			}
			
			return true;
		}
		
		/* ==========================================================
		   3. REPORTS                   [ Abdullah / Student C ]
		   ========================================================== */
		
		// Who goes where, by which route, and what it costs
		void reportAssignments() const
		{
			cout<<"\n==== EVACUATION ASSIGNMENTS ====\n";
			
			if (allocs.size() == 0)
			{
				cout<<"  No plan has been made yet.\n";
				return;
			}
			
			cout<<"  "<<left<<setw(5)<<"#"<<setw(22)<<"from"
			         <<setw(22)<<"to"<<right<<setw(8)<<"people"
			         <<setw(9)<<"metres"<<setw(9)<<"minutes"<<"\n";
			cout<<"  "<<string(75, '-')<<"\n";
			
			LinkedList<Allocation>::Node *p = allocs.first();
			int total = 0;
			
			while (p != NULL)
			{
				const Allocation &a = p->data;
				
				cout<<"  "<<left<<setw(5)<<a.id
				         <<setw(22)<<nm(a.building)
				         <<setw(22)<<nm(sh[a.shelter].loc)
				         <<right<<setw(8)<<a.people
				         <<setw(9)<<a.cost
				         <<setw(9)<<fixed<<setprecision(1)
				         <<(a.cost / WALK_SPEED)<<"\n";
				
				cout<<"        route: "<<pathText(a.path, a.pathLen)<<"\n";
				
				total += a.people;
				p = p->next;
			}
			
			cout<<"  "<<string(75, '-')<<"\n";
			cout<<"  "<<total<<" people placed in "<<allocs.size()<<" group(s)\n";
		}
		
		// Who is still waiting, and why
		void reportUnserved() const
		{
			cout<<"\n==== UNSERVED PEOPLE ====\n";
			
			bool iso[MAX_LOC];
			computeIsolated(iso);
			
			int total = 0;
			
			for (int v = 0; v < nLoc; v++)
			{
				if (locs[v].type != BUILDING || !locs[v].affected)
				{
					continue;
				}
				
				// not named "left": that would hide the std::left manipulator
				int remaining = locs[v].population - locs[v].evacuated;
				
				if (remaining <= 0)
				{
					continue;
				}
				
				total += remaining;
				
				cout<<"  "<<left<<setw(22)<<nm(v)
				         <<right<<setw(6)<<remaining<<" people   reason: ";
				
				if (iso[v])
				{
					cout<<"cut off from every safe shelter\n";
				}
				else if (!planned)
				{
					cout<<"no evacuation plan has been made yet\n";
				}
				else
				{
					cout<<"every reachable shelter is full or unsafe\n";
				}
			}
			
			if (total == 0)
			{
				cout<<"  Everyone in the affected buildings has a place.\n";
			}
			else
			{
				cout<<"  "<<string(60, '-')<<"\n";
				cout<<"  TOTAL UNSERVED: "<<total<<" people\n";
			}
		}
		
		// Shelter use, busiest first. Sorted with MERGE SORT.
		void reportShelters() const
		{
			cout<<"\n==== SHELTER UTILISATION ====   (merge sort, by use)\n";
			
			ReportRow rows[MAX_SH];
			
			for (int s = 0; s < nSh; s++)
			{
				int v = sh[s].loc;
				
				rows[s].id = locs[v].id;
				rows[s].index = s;
				rows[s].a = sh[s].occupancy;
				rows[s].b = sh[s].capacity;
				rows[s].c = sh[s].safe ? 1 : 0;
				rows[s].name = locs[v].name;
				rows[s].d = 0.0;
				
				if (sh[s].capacity > 0)
				{
					rows[s].d = 100.0 * sh[s].occupancy / sh[s].capacity;
				}
			}
			
			long long comps = 0;
			mergeSort(rows, nSh, byUtilDesc, comps);
			
			cout<<"  "<<left<<setw(22)<<"shelter"<<right
			         <<setw(10)<<"used"<<setw(10)<<"capacity"
			         <<setw(9)<<"percent"<<setw(10)<<"safe"<<"\n";
			cout<<"  "<<string(61, '-')<<"\n";
			
			int used = 0, cap = 0;
			
			for (int i = 0; i < nSh; i++)
			{
				cout<<"  "<<left<<setw(22)<<rows[i].name<<right
				         <<setw(10)<<rows[i].a<<setw(10)<<rows[i].b
				         <<setw(8)<<fixed<<setprecision(1)<<rows[i].d<<"%"
				         <<setw(10)<<(rows[i].c == 1 ? "yes" : "NO")<<"\n";
				
				used += rows[i].a;
				cap += rows[i].b;
			}
			
			cout<<"  "<<string(61, '-')<<"\n";
			cout<<"  total "<<used<<" of "<<cap<<" places used";
			cout<<"   ("<<comps<<" comparisons to sort)\n";
		}
		
		// What every rescue unit is doing right now
		void reportResources() const
		{
			cout<<"\n==== RESCUE UNITS ====\n";
			cout<<"  "<<left<<setw(6)<<"id"<<setw(18)<<"name"
			         <<setw(14)<<"type"<<setw(22)<<"at"<<"status\n";
			cout<<"  "<<string(78, '-')<<"\n";
			
			for (int r = 0; r < nRes; r++)
			{
				cout<<"  "<<left<<setw(6)<<res[r].id
				         <<setw(18)<<res[r].name
				         <<setw(14)<<resTypeName(res[r].type)
				         <<setw(22)<<nm(res[r].loc);
				
				if (res[r].available)
				{
					cout<<"free\n";
				}
				else
				{
					int i = res[r].task;
					cout<<"busy with incident #"<<inc[i].id
					         <<" ("<<incTypeName(inc[i].type)<<" sev "<<inc[i].severity<<")\n";
				}
			}
			
			cout<<"  "<<string(78, '-')<<"\n";
			cout<<"  "<<availableCount()<<" of "<<nRes<<" unit(s) free\n";
		}
		
		// The roads that will queue up, worst first. Sorted with MERGE SORT.
		// Minutes to clear a road = people routed over it / its capacity.
		void reportBottlenecks() const
		{
			cout<<"\n==== ROAD BOTTLENECKS ====   (merge sort, worst first)\n";
			
			if (!planned)
			{
				cout<<"  No plan has been made yet, so no road carries anyone.\n";
				return;
			}
			
			static int flow[MAX_LOC][MAX_LOC];
			computeFlows(flow);
			
			RoadRow rows[MAX_LOC * 4];
			int n = 0;
			
			for (int u = 0; u < nLoc && n < MAX_LOC * 4; u++)
			{
				for (int v = u + 1; v < nLoc && n < MAX_LOC * 4; v++)
				{
					if (!g->edge(u, v).exists || flow[u][v] == 0)
					{
						continue;
					}
					
					rows[n].id = u * 1000 + v;
					rows[n].u = u;
					rows[n].v = v;
					rows[n].flow = flow[u][v];
					rows[n].cap = g->edge(u, v).cap;
					rows[n].minutes = 0.0;
					
					if (rows[n].cap > 0)
					{
						rows[n].minutes = (double)rows[n].flow / rows[n].cap;
					}
					
					n++;
				}
			}
			
			if (n == 0)
			{
				cout<<"  No road carries any group.\n";
				return;
			}
			
			mergeSort(rows, n, byMinutesDesc);
			
			cout<<"  "<<left<<setw(42)<<"road"<<right
			         <<setw(9)<<"people"<<setw(9)<<"per min"
			         <<setw(10)<<"minutes"<<"\n";
			cout<<"  "<<string(70, '-')<<"\n";
			
			int show = n < 10 ? n : 10;
			
			for (int i = 0; i < show; i++)
			{
				string road = locs[rows[i].u].name + " - " + locs[rows[i].v].name;
				
				cout<<"  "<<left<<setw(42)<<road<<right
				         <<setw(9)<<rows[i].flow<<setw(9)<<rows[i].cap
				         <<setw(10)<<fixed<<setprecision(2)
				         <<rows[i].minutes<<"\n";
			}
			
			cout<<"  "<<string(70, '-')<<"\n";
			cout<<"  worst road needs about "<<fixed<<setprecision(2)
			         <<rows[0].minutes<<" minutes to clear\n";
		}
		
		// Which places need attention first. Sorted with QUICK SORT.
		void reportRiskZones() const
		{
			cout<<"\n==== RANKED HIGH RISK ZONES ====   (quick sort, by risk)\n";
			
			bool iso[MAX_LOC];
			computeIsolated(iso);
			
			ReportRow rows[MAX_LOC];
			int n = 0;
			
			for (int v = 0; v < nLoc; v++)
			{
				int score = riskScore(v, iso);
				
				if (score <= 0)
				{
					continue;
				}
				
				rows[n].id = locs[v].id;
				rows[n].index = v;
				rows[n].a = score;
				rows[n].b = iso[v] ? 1 : 0;
				rows[n].name = locs[v].name;
				n++;
			}
			
			if (n == 0)
			{
				cout<<"  Nothing is at risk right now.\n";
				return;
			}
			
			long long comps = 0;
			quickSort(rows, n, byValueDesc, comps);
			
			cout<<"  "<<left<<setw(5)<<"rank"<<setw(24)<<"location"
			         <<right<<setw(8)<<"risk"<<"   note\n";
			cout<<"  "<<string(60, '-')<<"\n";
			
			int show = n < 10 ? n : 10;
			
			for (int i = 0; i < show; i++)
			{
				cout<<"  "<<left<<setw(5)<<(i + 1)
				         <<setw(24)<<nm(rows[i].index)
				         <<right<<setw(8)<<rows[i].a<<"   ";
				
				if (rows[i].b == 1)
				{
					cout<<"CUT OFF from every safe shelter";
				}
				
				cout<<"\n";
			}
			
			cout<<"  "<<string(60, '-')<<"\n";
			cout<<"  "<<n<<" place(s) at risk ("<<comps<<" comparisons to sort)\n";
		}
		
		// Same order the dispatcher takes them, because the comparator is
		// the same rule the heap uses.
		void reportIncidents() const
		{
			cout<<"\n==== INCIDENTS ====   (merge sort, same rule as the heap)\n";
			
			ReportRow rows[MAX_INC];
			
			for (int i = 0; i < nInc; i++)
			{
				rows[i].id = inc[i].id;
				rows[i].index = i;
				rows[i].a = inc[i].severity;
				rows[i].b = inc[i].people;
				rows[i].c = inc[i].time;
				rows[i].name = locs[inc[i].loc].name;
			}
			
			mergeSort(rows, nInc, byPriorityFirst);
			
			cout<<"  "<<left<<setw(7)<<"id"<<setw(13)<<"type"
			         <<setw(22)<<"where"<<right<<setw(5)<<"sev"
			         <<setw(8)<<"people"<<setw(7)<<"t"<<"   state\n";
			cout<<"  "<<string(76, '-')<<"\n";
			
			for (int k = 0; k < nInc; k++)
			{
				int i = rows[k].index;
				
				cout<<"  "<<left<<setw(7)<<inc[i].id
				         <<setw(13)<<incTypeName(inc[i].type)
				         <<setw(22)<<nm(inc[i].loc)
				         <<right<<setw(5)<<inc[i].severity
				         <<setw(8)<<inc[i].people
				         <<setw(7)<<inc[i].time<<"   ";
				
				if (inc[i].state == WAITING)
				{
					cout<<"WAITING\n";
				}
				else if (inc[i].state == ASSIGNED)
				{
					cout<<"ASSIGNED to "<<res[inc[i].resource].name<<"\n";
				}
				else if (inc[i].state == COMPLETED)
				{
					cout<<"COMPLETED\n";
				}
				else
				{
					cout<<"NO_ROUTE\n";
				}
			}
			
			cout<<"  "<<string(76, '-')<<"\n";
			cout<<"  "<<nInc<<" incident(s), "<<heap.getSize()<<" still waiting\n";
		}
		
		// Everything that happened, in the order it happened
		void reportLog() const
		{
			cout<<"\n==== EVENT LOG ====\n";
			
			LinkedList<LogEntry>::Node *p = events.first();
			
			while (p != NULL)
			{
				cout<<"  "<<setw(4)<<p->data.id<<"  t="<<setw(3)
				         <<p->data.time<<"  "<<p->data.text<<"\n";
				
				p = p->next;
			}
			
			cout<<"  "<<events.size()<<" entr(y/ies)\n";
		}
		
		/* ==========================================================
		   4. INCIDENTS                 [ Irtiza / Student B ]
		   ========================================================== */
		
		// Checked first, so a bad report never goes half way in. queueIt is
		// false for the starting batch, so rebuildQueue() can build the
		// heap in one O(n) pass instead of n inserts.
		bool registerIncident(int id, int locId, IncType type, int severity,
		                      int people, bool queueIt = true)
		{
			if (nInc >= MAX_INC)
			{
				reject("too many incidents");
				return false;
			}
			
			int v = locIdx(locId);
			
			if (v < 0)
			{
				reject("that location does not exist");
				return false;
			}
			
			if (severity < 1 || severity > 5)
			{
				reject("severity must be between 1 and 5");
				return false;
			}
			
			if (people < 0)
			{
				reject("affected people cannot be negative");
				return false;
			}
			
			// the ID must be free even among the ones already completed,
			// otherwise two different events would share a number
			if (incIdxAny(id) >= 0)
			{
				ostringstream m;
				m<<"incident ID "<<id<<" has already been used";
				reject(m.str());
				return false;
			}
			
			inc[nInc].id = id;
			inc[nInc].loc = v;
			inc[nInc].type = type;
			inc[nInc].severity = severity;
			inc[nInc].people = people;
			inc[nInc].time = clock;
			inc[nInc].state = WAITING;
			inc[nInc].resource = -1;
			
			incIndex.insert(id, nInc);
			
			if (queueIt)
			{
				heap.insert(nInc);
				
				ostringstream m;
				m<<"Incident #"<<id<<" "<<incTypeName(type)<<" at "<<nm(v)
				 <<", severity "<<severity<<", "<<people<<" people affected";
				logEvent(m.str());
			}
			
			nInc++;
			
			return true;
		}
		
		// Puts every WAITING incident into the heap in one go.
		// Floyd's build-heap is O(n); doing n inserts would be O(n log n).
		void rebuildQueue()
		{
			int list[MAX_INC];
			int n = 0;
			
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].state == WAITING)
				{
					list[n++] = i;
				}
			}
			
			heap.build(list, n);
			
			ostringstream m;
			m<<"Priority queue built from "<<n<<" waiting incident(s) in one O(n) pass";
			logEvent(m.str());
		}
		
		// heap.update() re-sifts the task, so the queue is right again in
		// O(log n) with no rebuild.
		bool reviseIncident(int id, int newSeverity, int newPeople)
		{
			int i = incIdx(id);
			
			if (i < 0)
			{
				reject("no active incident with that ID");
				return false;
			}
			
			if (newSeverity < 1 || newSeverity > 5)
			{
				reject("severity must be between 1 and 5");
				return false;
			}
			
			if (newPeople < 0)
			{
				reject("affected people cannot be negative");
				return false;
			}
			
			int oldSev = inc[i].severity;
			int oldPpl = inc[i].people;
			
			inc[i].severity = newSeverity;
			inc[i].people = newPeople;
			
			ostringstream m;
			m<<"Incident #"<<id<<" revised: severity "<<oldSev<<" -> "<<newSeverity
			 <<", people "<<oldPpl<<" -> "<<newPeople;
			logEvent(m.str());
			
			if (heap.update(i))
			{
				int top = -1;
				
				if (heap.peek(top))
				{
					ostringstream t;
					t<<"Queue re-ordered, the most urgent task is now #"<<inc[top].id;
					logEvent(t.str());
				}
			}
			else
			{
				// LIMITATION: a dispatched task has left the heap, so its
				// priority cannot move. The unit is not called back.
				logEvent("Note: this incident is already being handled, so the"
				         " queue order does not change");
			}
			
			return true;
		}
		
		/* ==========================================================
		   5. RESOURCE DISPATCH         [ Irtiza / Student B ]
		   ========================================================== */
		
		// Sends the best unit to the most urgent task. One number decides:
		// score = travel cost + 300 if the wrong type, so urgency,
		// distance and suitability are weighed together.
		bool dispatchNext()
		{
			int i = -1;
			
			if (!heap.peek(i))
			{
				cout<<"  > No waiting tasks.\n";
				return false;
			}
			
			if (availableCount() == 0)
			{
				ostringstream m;
				m<<"INSUFFICIENT RESOURCES: all "<<nRes<<" unit(s) are busy; "
				 <<heap.getSize()<<" task(s) wait. Top task #"<<inc[i].id
				 <<" stays first in the queue";
				logEvent(m.str());
				return false;
			}
			
			// ONE Dijkstra, FROM the incident. Roads are two way, so dist[x]
			// is the cost from a unit at x. Saves one run per unit.
			int dist[MAX_LOC], parent[MAX_LOC];
			g->dijkstra(inc[i].loc, RESCUE, dist, parent);
			
			// busy units are never even looked at, so the same unit can
			// never end up holding two tasks
			int best = -1;
			int bestScore = INF;
			
			for (int r = 0; r < nRes; r++)
			{
				if (!res[r].available || dist[res[r].loc] >= INF)
				{
					continue;
				}
				
				int score = dist[res[r].loc];
				
				if (res[r].type != preferredUnit(inc[i].type))
				{
					score += MISMATCH_PENALTY;
				}
				
				if (score < bestScore)
				{
					bestScore = score;
					best = r;
				}
			}
			
			heap.extractMax(i);
			
			// nobody can get there, so park it. afterNetworkChange() puts it
			// back in the queue the moment a road changes.
			if (best == -1)
			{
				inc[i].state = NO_ROUTE;
				
				ostringstream m;
				m<<"Incident #"<<inc[i].id<<" at "<<nm(inc[i].loc)
				 <<": no free unit can reach it (routes blocked) -> marked NO_ROUTE,"
				   " it will be re-queued when a road changes";
				logEvent(m.str());
				
				return true;
			}
			
			assign(i, best, dist[res[best].loc], parent);
			
			return true;
		}
		
		// Keeps dispatching until the queue is empty or no unit is free
		void dispatchAll()
		{
			while (dispatchNext())
			{
				// dispatchNext does the work and the logging
			}
		}
		
		// An operator picks the unit instead of the system. Every reason
		// for refusing is spelled out, so nothing fails silently.
		bool manualAssign(int incidentId, int unitId)
		{
			int i = incIdx(incidentId);
			
			if (i < 0)
			{
				reject("no active incident with that ID");
				return false;
			}
			
			int r = resIdx(unitId);
			
			if (r < 0)
			{
				reject("no rescue unit with that ID");
				return false;
			}
			
			if (inc[i].state != WAITING && inc[i].state != NO_ROUTE)
			{
				reject("that incident is already being handled");
				return false;
			}
			
			if (!res[r].available)
			{
				ostringstream m;
				m<<res[r].name<<" is already on incident #"<<inc[res[r].task].id
				 <<" - double assignment prevented";
				reject(m.str());
				return false;
			}
			
			int dist[MAX_LOC], parent[MAX_LOC];
			g->dijkstra(inc[i].loc, RESCUE, dist, parent);
			
			if (dist[res[r].loc] >= INF)
			{
				ostringstream m;
				m<<res[r].name<<" has no route to "<<nm(inc[i].loc);
				reject(m.str());
				return false;
			}
			
			// the task leaves the queue from the middle, which pos[]
			// inside the heap makes an O(log n) job
			heap.remove(i);
			
			logEvent("Manual assignment by the operator:");
			assign(i, r, dist[res[r].loc], parent);
			
			return true;
		}
		
		// The unit is freed AT the incident, because that is where it now
		// is. The ID leaves the AVL tree, the record stays in the array.
		bool completeTask(int incidentId)
		{
			int i = incIdx(incidentId);
			
			if (i < 0)
			{
				reject("no active incident with that ID");
				return false;
			}
			
			if (inc[i].state != ASSIGNED)
			{
				reject("only a task that has been assigned can be completed");
				return false;
			}
			
			int r = inc[i].resource;
			
			res[r].loc = inc[i].loc;
			res[r].available = true;
			res[r].task = -1;
			
			inc[i].state = COMPLETED;
			inc[i].resource = -1;
			
			incIndex.remove(incidentId);
			
			ostringstream m;
			m<<"Incident #"<<incidentId<<" COMPLETED. "<<res[r].name
			 <<" is free again at "<<nm(res[r].loc);
			logEvent(m.str());
			
			return true;
		}
		
		/* ==========================================================
		   6. DYNAMIC UPDATES AND UNDO  [ Irtiza / Student B ]
		   ========================================================== */
		
		// record = true pushes the OLD value on the stack. The undo calls
		// this same function with record = false, so it is not re-pushed.
		bool setRoadStatus(int idA, int idB, Status s, bool record = true)
		{
			int a = locIdx(idA);
			int b = locIdx(idB);
			
			if (a < 0 || b < 0 || !g->edge(a, b).exists)
			{
				ostringstream m;
				m<<"there is no road between "<<idA<<" and "<<idB;
				reject(m.str());
				return false;
			}
			
			Status old = g->edge(a, b).status;
			
			if (old == s)
			{
				cout<<"  > That road is already "<<statusName(s)<<"\n";
				return false;
			}
			
			g->setStatus(a, b, s);
			
			if (record)
			{
				Action act;
				act.type = ACT_EDGE_STATUS;
				act.a = a;
				act.b = b;
				act.oldValue = (int)old;
				
				undoStack.push(act);
			}
			
			ostringstream m;
			m<<(record ? "" : "UNDO: ")<<"Road "<<locs[a].name<<" - "<<locs[b].name
			 <<": "<<statusName(old)<<" -> "<<statusName(s);
			logEvent(m.str());
			
			afterNetworkChange();
			
			return true;
		}
		
		// If the new capacity is below what is inside, the re-plan moves
		// the extra people, so occupancy never stays above capacity.
		bool setShelterCapacity(int locId, int newCap, bool record = true)
		{
			int v = locIdx(locId);
			
			if (v < 0 || shelterAt[v] < 0)
			{
				reject("that location is not a shelter");
				return false;
			}
			
			if (newCap < 0)
			{
				reject("capacity cannot be negative");
				return false;
			}
			
			int s = shelterAt[v];
			int old = sh[s].capacity;
			
			if (old == newCap)
			{
				cout<<"  > That capacity is already "<<newCap<<"\n";
				return false;
			}
			
			if (record)
			{
				Action act;
				act.type = ACT_CAPACITY;
				act.a = s;
				act.b = 0;
				act.oldValue = old;
				
				undoStack.push(act);
			}
			
			sh[s].capacity = newCap;
			
			ostringstream m;
			m<<(record ? "" : "UNDO: ")<<"Shelter "<<locs[v].name<<" capacity "
			 <<old<<" -> "<<newCap;
			
			if (newCap < sh[s].occupancy)
			{
				m<<" (that is below the "<<sh[s].occupancy
				 <<" people already there, the plan will move them)";
			}
			
			logEvent(m.str());
			
			afterNetworkChange();
			
			return true;
		}
		
		// Unsafe also closes the vertex, so no route passes THROUGH it. It
		// can still be reached, so the planner can name it when skipping.
		bool setShelterSafety(int locId, bool safe, bool record = true)
		{
			int v = locIdx(locId);
			
			if (v < 0 || shelterAt[v] < 0)
			{
				reject("that location is not a shelter");
				return false;
			}
			
			int s = shelterAt[v];
			bool old = sh[s].safe;
			
			if (old == safe)
			{
				cout<<"  > That shelter is already marked "
				         <<(safe ? "safe" : "unsafe")<<"\n";
				return false;
			}
			
			if (record)
			{
				Action act;
				act.type = ACT_SAFETY;
				act.a = s;
				act.b = 0;
				act.oldValue = old ? 1 : 0;
				
				undoStack.push(act);
			}
			
			sh[s].safe = safe;
			g->setClosed(v, !safe);
			
			ostringstream m;
			m<<(record ? "" : "UNDO: ")<<"Shelter "<<locs[v].name<<" is now "
			 <<(safe ? "SAFE" : "UNSAFE");
			logEvent(m.str());
			
			afterNetworkChange();
			
			return true;
		}
		
		// Pops the newest change and calls the same setter with the old
		// value, so an undo is validated and logged like any change.
		// LIFO: two changes undo in reverse order.
		bool undoLast()
		{
			Action a;
			
			if (!undoStack.pop(a))
			{
				cout<<"  > Nothing to undo.\n";
				return false;
			}
			
			if (a.type == ACT_EDGE_STATUS)
			{
				setRoadStatus(locs[a.a].id, locs[a.b].id, (Status)a.oldValue, false);
			}
			else if (a.type == ACT_CAPACITY)
			{
				setShelterCapacity(locs[sh[a.a].loc].id, a.oldValue, false);
			}
			else
			{
				setShelterSafety(locs[sh[a.a].loc].id, a.oldValue == 1, false);
			}
			
			return true;
		}
		
		int undoDepth() const
		{
			return undoStack.size();
		}
		
		/* ==========================================================
		   7. LOOKING INSIDE THE STRUCTURES   [ Irtiza / Student B ]
		   ========================================================== */
		
		// Prints the heap as an array and checks the heap property.
		// Children of slot i are 2i+1 and 2i+2.
		void showHeap() const
		{
			cout<<"\n==== PRIORITY QUEUE (binary max heap) ====\n";
			
			if (heap.getSize() == 0)
			{
				cout<<"  The queue is empty.\n";
				return;
			}
			
			cout<<"  slot  incident   sev  people  time\n";
			cout<<"  "<<string(40, '-')<<"\n";
			
			for (int k = 0; k < heap.getSize(); k++)
			{
				int i = heap.at(k);
				
				cout<<"  "<<setw(4)<<k<<"  #"<<setw(7)<<inc[i].id
				         <<setw(6)<<inc[i].severity
				         <<setw(8)<<inc[i].people
				         <<setw(6)<<inc[i].time<<"\n";
			}
			
			cout<<"  "<<string(40, '-')<<"\n";
			cout<<"  parent of slot i is (i-1)/2, children are 2i+1 and 2i+2\n";
			cout<<"  heap property holds: "<<(heap.isValid() ? "YES" : "NO")<<"\n";
		}
		
		// Shows both AVL trees: size, height, how many rotations it took
		// to stay balanced, the three traversals, and the shape.
		void showTrees() const
		{
			cout<<"\n==== AVL TREES ====\n";
			
			cout<<"\n  locIndex   (location ID -> index in locs[])\n";
			cout<<"    keys      : "<<locIndex.size()<<"\n";
			cout<<"    height    : "<<locIndex.treeHeight()
			         <<"   (empty tree is -1, a single node is 0)\n";
			cout<<"    rotations : "<<locIndex.getRotations()
			         <<"   (this is what keeps it from becoming a linked list)\n";
			cout<<"    valid     : "<<(locIndex.isValid() ? "YES" : "NO")<<"\n";
			
			cout<<"    in order  : ";
			locIndex.inOrder();
			cout<<"\n    pre order : ";
			locIndex.preOrder();
			cout<<"\n    post order: ";
			locIndex.postOrder();
			cout<<"\n\n    shape (root on the left, right subtree on top):\n";
			locIndex.printShape();
			
			cout<<"\n  incIndex   (ACTIVE incident ID -> index in inc[])\n";
			cout<<"    keys      : "<<incIndex.size()
			         <<"   (completed incidents are deleted from here)\n";
			cout<<"    height    : "<<incIndex.treeHeight()<<"\n";
			cout<<"    rotations : "<<incIndex.getRotations()<<"\n";
			cout<<"    valid     : "<<(incIndex.isValid() ? "YES" : "NO")<<"\n";
			
			cout<<"    in order  : ";
			incIndex.inOrder();
			cout<<"\n\n    shape:\n";
			incIndex.printShape();
		}
		
		// Shows the AVL search doing its job on one ID
		void findLocation(int id) const
		{
			cout<<"\n==== AVL SEARCH ====\n";
			
			int v = -1;
			
			if (locIndex.search(id, v))
			{
				cout<<"  Found "<<id<<" -> locs["<<v<<"] = "<<locs[v].name<<"\n";
				cout<<"  population "<<locs[v].population
				         <<", evacuated so far "<<locs[v].evacuated<<"\n";
				cout<<"  at most "<<(locIndex.treeHeight() + 1)
				         <<" comparisons were needed, not "<<nLoc<<"\n";
			}
			else
			{
				cout<<"  No location with ID "<<id<<"\n";
			}
		}
		
		// Both sides of every assignment must agree. If assign() or
		// completeTask() ever set only one side, this catches it.
		bool resourcesConsistent() const
		{
			for (int r = 0; r < nRes; r++)
			{
				if (res[r].available)
				{
					if (res[r].task != -1)
					{
						return false;          // free but still holding a task
					}
				}
				else
				{
					int i = res[r].task;
					
					if (i < 0 || i >= nInc)
					{
						return false;
					}
					
					if (inc[i].state != ASSIGNED || inc[i].resource != r)
					{
						return false;          // the two sides disagree
					}
				}
			}
			
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].state == ASSIGNED)
				{
					int r = inc[i].resource;
					
					if (r < 0 || r >= nRes || res[r].task != i || res[r].available)
					{
						return false;
					}
				}
			}
			
			return true;
		}
		
		// No shelter may ever hold more people than it has places for
		bool overAllocated() const
		{
			for (int s = 0; s < nSh; s++)
			{
				if (sh[s].occupancy > sh[s].capacity)
				{
					return true;
				}
			}
			
			return false;
		}
		
		/* ==========================================================
		   SMALL GETTERS USED BY THE TESTS
		   ========================================================== */
		
		int locationCount() const  { return nLoc; }
		int shelterCount() const   { return nSh; }
		int resourceCount() const  { return nRes; }
		int incidentCount() const  { return nInc; }
		int roadCount() const      { return nEdges; }
		int waitingCount() const   { return heap.getSize(); }
		int allocationCount() const { return allocs.size(); }
		bool hasPlan() const       { return planned; }
		bool heapValid() const     { return heap.isValid(); }
		bool treesValid() const    { return locIndex.isValid() && incIndex.isValid(); }
		
		int unservedTotal() const
		{
			int total = 0;
			
			for (int v = 0; v < nLoc; v++)
			{
				if (locs[v].type == BUILDING && locs[v].affected)
				{
					total += locs[v].population - locs[v].evacuated;
				}
			}
			
			return total;
		}
		
		int incidentState(int id) const
		{
			for (int i = 0; i < nInc; i++)
			{
				if (inc[i].id == id)
				{
					return (int)inc[i].state;
				}
			}
			
			return -1;
		}
		
		/* ==========================================================
		   8. ROUTE ANALYSIS            [ Hamza / Student A ]
		   ========================================================== */
		
		// Part 1 uses DFS to split the campus into zones. A zone that
		// holds buildings but no safe shelter is a DISCONNECTED ZONE:
		// nobody inside it can walk out.
		// Part 2 runs BFS from every affected building and lists the
		// shelters it can still reach, counted in hops.
		void routeAnalysis() const
		{
			cout<<"\n==== ROUTE ANALYSIS ====\n";
			
			int comp[MAX_LOC];
			int zones = g->components(EVACUEE, comp);
			
			cout<<"\n  Part 1 - connected zones found by DFS: "<<zones<<"\n";
			
			for (int z = 0; z < zones; z++)
			{
				int buildings = 0, people = 0, safeShelters = 0;
				
				cout<<"\n    Zone "<<z<<":\n      ";
				
				for (int v = 0; v < nLoc; v++)
				{
					if (comp[v] != z)
					{
						continue;
					}
					
					cout<<nm(v)<<"  ";
					
					if (locs[v].type == BUILDING)
					{
						buildings++;
						people += locs[v].population;
					}
					
					if (shelterAt[v] >= 0 && sh[shelterAt[v]].safe)
					{
						safeShelters++;
					}
				}
				
				cout<<"\n      "<<buildings<<" building(s), "<<people
				    <<" people, "<<safeShelters<<" safe shelter(s)";
				
				if (buildings > 0 && safeShelters == 0)
				{
					cout<<"\n      DISCONNECTED ZONE: "<<people
					    <<" people here have no safe shelter to walk to";
				}
				
				cout<<"\n";
			}
			
			// components() marks a closed vertex -2, so it joins no zone
			for (int v = 0; v < nLoc; v++)
			{
				if (comp[v] == -2)
				{
					cout<<"\n    "<<nm(v)
					    <<" is CLOSED to evacuees, so no route passes through it\n";
				}
			}
			
			cout<<"\n  Part 2 - shelters each affected building can reach (BFS)\n";
			
			int hops[MAX_LOC], parent[MAX_LOC], order[MAX_LOC];
			
			for (int v = 0; v < nLoc; v++)
			{
				if (locs[v].type != BUILDING || !locs[v].affected)
				{
					continue;
				}
				
				g->bfs(v, EVACUEE, hops, parent, order);
				
				cout<<"\n    "<<nm(v)<<" ("<<locs[v].population<<" people): ";
				
				int found = 0;
				
				for (int s = 0; s < nSh; s++)
				{
					int w = sh[s].loc;
					
					if (hops[w] < 0)
					{
						continue;            // BFS never reached it
					}
					
					cout<<"\n        "<<nm(w)<<"  "<<hops[w]<<" hop(s)";
					
					if (!sh[s].safe)
					{
						cout<<"  [UNSAFE]";
					}
					
					found++;
				}
				
				if (found == 0)
				{
					cout<<"NONE -> no feasible evacuation route";
				}
				
				cout<<"\n";
			}
		}
		
		// The BFS visiting order, level by level. A queue is FIFO, so
		// everything one hop away comes out before anything two hops away.
		void showBFSOrder(int locId) const
		{
			int v = locIdx(locId);
			
			if (v < 0)
			{
				reject("that location does not exist");
				return;
			}
			
			int hops[MAX_LOC], parent[MAX_LOC], order[MAX_LOC];
			int visited = g->bfs(v, EVACUEE, hops, parent, order);
			
			cout<<"\n==== BFS ORDER FROM "<<nm(v)<<" ====\n";
			cout<<"  "<<visited<<" of "<<nLoc<<" locations reached\n";
			
			int level = -1;
			
			for (int i = 0; i < visited; i++)
			{
				int u = order[i];
				
				if (hops[u] != level)
				{
					level = hops[u];
					cout<<"\n  level "<<level<<" : ";
				}
				
				cout<<nm(u)<<"  ";
			}
			
			cout<<"\n\n  The queue is FIFO, so a whole level comes out"
			      " before the next one starts.\n";
		}
		
		// One Dijkstra from the building, then every shelter with its
		// cost, walking time, free places, safety and full route. At the
		// end it recommends one, or explains why none works.
		void showRoutes(int locId) const
		{
			int b = locIdx(locId);
			
			if (b < 0)
			{
				reject("that location does not exist");
				return;
			}
			
			int dist[MAX_LOC], parent[MAX_LOC];
			g->dijkstra(b, EVACUEE, dist, parent);
			
			cout<<"\n==== ROUTES FROM "<<nm(b)<<" ====\n";
			cout<<"  "<<locs[b].population<<" people to move\n";
			
			int best = -1;
			
			for (int s = 0; s < nSh; s++)
			{
				int w = sh[s].loc;
				int free = sh[s].capacity - sh[s].occupancy;
				
				cout<<"\n  "<<nm(w)<<"\n";
				
				if (dist[w] >= INF)
				{
					cout<<"    unreachable, every route is blocked\n";
					continue;
				}
				
				cout<<"    cost "<<dist[w]<<" m, about "
				    <<fixed<<setprecision(1)<<(dist[w] / WALK_SPEED)<<" min walk\n";
				cout<<"    "<<free<<" free place(s) of "<<sh[s].capacity
				    <<", "<<(sh[s].safe ? "safe" : "UNSAFE")<<"\n";
				
				int path[MAX_PATH];
				int len = g->buildpath(b, w, parent, path, MAX_PATH);
				
				if (len > 0)
				{
					cout<<"    route: "<<pathText(path, len)<<"\n";
				}
				
				// the first safe shelter with room, nearest first
				if (sh[s].safe && free > 0 && (best == -1 || dist[w] < dist[sh[best].loc]))
				{
					best = s;
				}
			}
			
			cout<<"\n  RECOMMENDED: ";
			
			if (best >= 0)
			{
				cout<<nm(sh[best].loc)<<" at "<<dist[sh[best].loc]
				    <<" m, the nearest safe shelter that still has room\n";
			}
			else
			{
				cout<<"none. Every shelter is unreachable, unsafe, or full.\n";
			}
		}
};

#endif
