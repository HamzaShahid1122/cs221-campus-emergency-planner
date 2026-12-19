#ifndef BENCHMARK_H
#define BENCHMARK_H

#include <iostream>
#include <iomanip>
#include <chrono>

#include "Structures.h"
#include "graph.h"
#include "AVLTree.h"
#include "TaskHeap.h"
#include "sorting.h"

using namespace std;

// shorthand, so the timing lines below stay on one line each
typedef chrono::high_resolution_clock Clock;
typedef chrono::time_point<Clock> Tick;

/*
  BENCHMARK

  The project asks us to compare performance on at least two dataset
  sizes and record the runtime, so we use three:

      small  ->   24 locations,    240 records
      medium ->  200 locations,  2 000 records
      large  -> 1000 locations, 10 000 records

  24 is the real campus. The other two are generated so we can see
  how each structure behaves when the data grows.

  At the end we print a growth check: how much slower an operation
  actually got from medium to large, next to what its Big-O says it
  should have been. That is the part that turns a table of numbers
  into an analysis.
*/

/* ==========================================================
   HELPERS
   ========================================================== */

// Our own generator (linear congruential). Not rand(), because we
// want the SAME numbers every run so the report table does not move.
class Rng
{
	public:
		unsigned long long state;
		
		Rng(unsigned long long seed)
		{
			state = seed;
		}
		
		// a whole number from 0 up to limit - 1
		int next(int limit)
		{
			state = state * 6364136223846793005ULL + 1442695040888963407ULL;
			
			if (limit <= 0)
			{
				return 0;
			}
			
			return (int)((state >> 33) % (unsigned long long)limit);
		}
};

// A small record, only used for the sorting and searching tests
struct Rec
{
	int id;
	int value;
};

bool recById(const Rec &a, const Rec &b)
{
	return a.id < b.id;
}

int recKey(const Rec &a)
{
	return a.id;
}

// Stops the compiler deleting a loop whose result nobody uses,
// which would "measure" 0 nanoseconds.
volatile int sink = 0;

// Average time of ONE call, in microseconds. Small operations are
// repeated because one is too fast for the clock to see.
template <typename F>
double timeIt(F f, int reps)
{
	Tick t0 = Clock::now();
	
	for (int i = 0; i < reps; i++)
	{
		f();
	}
	
	Tick t1 = Clock::now();
	
	return chrono::duration<double, micro>(t1 - t0).count() / reps;
}

// A random campus that is always in one piece: a random tree first
// (every new vertex joins an older one), then 2n extra roads, then a
// few blocked and hazardous ones so the cost model gets used.
inline void randomCampus(Graph &g, int n, Rng &rng)
{
	for (int v = 1; v < n; v++)
	{
		g.addEdge(rng.next(v), v, 50 + rng.next(250), 20 + rng.next(60));
	}
	
	for (int k = 0; k < 2 * n; k++)
	{
		g.addEdge(rng.next(n), rng.next(n), 50 + rng.next(250), 20 + rng.next(60));
	}
	
	for (int k = 0; k < n / 10; k++)
	{
		int u = rng.next(n);
		int v = rng.next(n);
		
		if (k % 2 == 0)
		{
			g.setStatus(u, v, BLOCKED);
		}
		else
		{
			g.setStatus(u, v, HAZARDOUS);
		}
	}
}

// One line of a results table
inline void row(const string &what, double small, double medium, double large)
{
	cout<<"  "<<left<<setw(26)<<what<<right
	         <<setw(12)<<fixed<<setprecision(3)<<small
	         <<setw(12)<<medium
	         <<setw(12)<<large<<"\n";
}

inline void tableHead(const string &title, const string &unit)
{
	cout<<"\n"<<title<<"   (times in "<<unit<<")\n";
	cout<<"  "<<left<<setw(26)<<"operation"<<right
	         <<setw(12)<<"small"<<setw(12)<<"medium"<<setw(12)<<"large"<<"\n";
	cout<<"  "<<string(62, '-')<<"\n";
}

/* ==========================================================
   GRAPH:  BFS, DFS components, Dijkstra
   ========================================================== */

// timings come back in out[] so the growth check can reuse them
inline void benchGraph(int n, int reps, double out[3])
{
	Rng rng(20250816);
	Graph g(n);
	randomCampus(g, n, rng);
	
	int *hops = new int[n];
	int *parent = new int[n];
	int *order = new int[n];
	int *comp = new int[n];
	int *dist = new int[n];
	
	out[0] = timeIt([&]() { sink += g.bfs(0, EVACUEE, hops, parent, order); }, reps);
	out[1] = timeIt([&]() { sink += g.components(EVACUEE, comp); }, reps);
	out[2] = timeIt([&]() { g.dijkstra(0, EVACUEE, dist, parent); sink += dist[n - 1]; }, reps);
	
	delete[] hops;
	delete[] parent;
	delete[] order;
	delete[] comp;
	delete[] dist;
}

/* ==========================================================
   HEAP:  insert everything, then take everything out
   ========================================================== */

// per single operation, in nanoseconds
inline void benchHeap(int m, double out[2])
{
	Rng rng(777);
	Incident *inc = new Incident[m];
	
	for (int i = 0; i < m; i++)
	{
		inc[i].id = 500 + i;
		inc[i].loc = 0;
		inc[i].type = FIRE;
		inc[i].severity = 1 + rng.next(5);
		inc[i].people = rng.next(300);
		inc[i].time = i;
		inc[i].state = WAITING;
		inc[i].resource = -1;
	}
	
	TaskHeap heap(inc, m);
	
	Tick t0 = Clock::now();
	
	for (int i = 0; i < m; i++)
	{
		heap.insert(i);
	}
	
	Tick t1 = Clock::now();
	
	int idx = -1;
	
	while (heap.extractMax(idx))
	{
		sink += idx;
	}
	
	Tick t2 = Clock::now();
	
	out[0] = chrono::duration<double, nano>(t1 - t0).count() / m;
	out[1] = chrono::duration<double, nano>(t2 - t1).count() / m;
	
	delete[] inc;
}

/* ==========================================================
   AVL TREE:  insert, search, delete
   ========================================================== */

// Keys 1..m shuffled first (Fisher-Yates). In order, every single
// insert would rotate, which is not the normal case.
inline void benchAVL(int m, double out[3])
{
	Rng rng(31337);
	int *keys = new int[m];
	
	for (int i = 0; i < m; i++)
	{
		keys[i] = i + 1;
	}
	
	for (int i = m - 1; i > 0; i--)
	{
		int j = rng.next(i + 1);
		int t = keys[i];
		keys[i] = keys[j];
		keys[j] = t;
	}
	
	AVLTree tree;
	
	Tick t0 = Clock::now();
	
	for (int i = 0; i < m; i++)
	{
		tree.insert(keys[i], i);
	}
	
	Tick t1 = Clock::now();
	
	for (int i = 0; i < m; i++)
	{
		int v = 0;
		
		if (tree.search(keys[i], v))
		{
			sink += v;
		}
	}
	
	Tick t2 = Clock::now();
	
	for (int i = 0; i < m; i++)
	{
		tree.remove(keys[i]);
	}
	
	Tick t3 = Clock::now();
	
	out[0] = chrono::duration<double, nano>(t1 - t0).count() / m;
	out[1] = chrono::duration<double, nano>(t2 - t1).count() / m;
	out[2] = chrono::duration<double, nano>(t3 - t2).count() / m;
	
	delete[] keys;
}

/* ==========================================================
   SORTING:  merge sort against quick sort
   ========================================================== */

// both sorts get the same data, copied from base[], so it is fair
inline void benchSort(int m, double outTime[2], long long outComps[2])
{
	Rng rng(9001);
	Rec *base = new Rec[m];
	Rec *work = new Rec[m];
	
	for (int i = 0; i < m; i++)
	{
		base[i].id = rng.next(1000000);
		base[i].value = i;
	}
	
	long long comps = 0;
	
	for (int i = 0; i < m; i++)
	{
		work[i] = base[i];
	}
	
	Tick t0 = Clock::now();
	mergeSort(work, m, recById, comps);
	Tick t1 = Clock::now();
	
	outTime[0] = chrono::duration<double, micro>(t1 - t0).count();
	outComps[0] = comps;
	sink += work[0].id;
	
	comps = 0;
	
	for (int i = 0; i < m; i++)
	{
		work[i] = base[i];
	}
	
	t0 = Clock::now();
	quickSort(work, m, recById, comps);
	t1 = Clock::now();
	
	outTime[1] = chrono::duration<double, micro>(t1 - t0).count();
	outComps[1] = comps;
	sink += work[0].id;
	
	delete[] base;
	delete[] work;
}

/* ==========================================================
   SEARCHING:  binary search against a plain linear scan
   ========================================================== */

inline void benchSearch(int m, double out[2])
{
	Rec *a = new Rec[m];
	
	for (int i = 0; i < m; i++)
	{
		a[i].id = i * 2;          // already sorted, and every id is even
		a[i].value = i;
	}
	
	const int LOOKUPS = 1000;
	
	// Keys spread over the WHOLE array. Looking only at the first
	// 1000 would make the linear scan do the same work at every size.
	int *want = new int[LOOKUPS];
	
	for (int k = 0; k < LOOKUPS; k++)
	{
		want[k] = (int)(((long long)k * m) / LOOKUPS) * 2;
	}
	
	Tick t0 = Clock::now();
	
	for (int k = 0; k < LOOKUPS; k++)
	{
		sink += binarySearch(a, m, want[k], recKey);
	}
	
	Tick t1 = Clock::now();
	
	for (int k = 0; k < LOOKUPS; k++)
	{
		int target = want[k];
		
		for (int i = 0; i < m; i++)
		{
			if (a[i].id == target)
			{
				sink += i;
				break;
			}
		}
	}
	
	Tick t2 = Clock::now();
	
	out[0] = chrono::duration<double, nano>(t1 - t0).count() / LOOKUPS;
	out[1] = chrono::duration<double, nano>(t2 - t1).count() / LOOKUPS;
	
	delete[] want;
	delete[] a;
}

/* ==========================================================
   THE GROWTH CHECK
   ========================================================== */

// Measured slowdown next to what Big-O predicts. Close means the
// measurement agrees with the complexity we claimed.
inline void growth(const string &what, double medium, double large, double expected)
{
	double measured = 0.0;
	
	if (medium > 0.0)
	{
		measured = large / medium;
	}
	
	cout<<"  "<<left<<setw(26)<<what<<right
	         <<setw(14)<<fixed<<setprecision(1)<<measured<<" x"
	         <<setw(14)<<expected<<" x\n";
}

/* ==========================================================
   RUN EVERYTHING
   ========================================================== */

inline void runBenchmark()
{
	const int LOC_S = 24,  LOC_M = 200,  LOC_L = 1000;
	const int REC_S = 240, REC_M = 2000, REC_L = 10000;
	
	cout<<"\n";
	cout<<"==================================================================\n";
	cout<<"  PERFORMANCE BENCHMARK\n";
	cout<<"  small  = "<<LOC_S<<" locations / "<<REC_S<<" records   (the real campus)\n";
	cout<<"  medium = "<<LOC_M<<" locations / "<<REC_M<<" records\n";
	cout<<"  large  = "<<LOC_L<<" locations / "<<REC_L<<" records\n";
	cout<<"==================================================================\n";
	
	// ---- graph ----
	double gS[3], gM[3], gL[3];
	
	benchGraph(LOC_S, 2000, gS);
	benchGraph(LOC_M, 100, gM);
	benchGraph(LOC_L, 5, gL);
	
	tableHead("1. GRAPH   (adjacency matrix)", "microseconds per call");
	row("BFS", gS[0], gM[0], gL[0]);
	row("DFS components", gS[1], gM[1], gL[1]);
	row("Dijkstra", gS[2], gM[2], gL[2]);
	
	// ---- heap ----
	double hS[2], hM[2], hL[2];
	
	benchHeap(REC_S, hS);
	benchHeap(REC_M, hM);
	benchHeap(REC_L, hL);
	
	tableHead("2. BINARY HEAP", "nanoseconds per operation");
	row("insert", hS[0], hM[0], hL[0]);
	row("extractMax", hS[1], hM[1], hL[1]);
	
	// ---- AVL ----
	double aS[3], aM[3], aL[3];
	
	benchAVL(REC_S, aS);
	benchAVL(REC_M, aM);
	benchAVL(REC_L, aL);
	
	tableHead("3. AVL TREE", "nanoseconds per operation");
	row("insert", aS[0], aM[0], aL[0]);
	row("search", aS[1], aM[1], aL[1]);
	row("delete", aS[2], aM[2], aL[2]);
	
	// ---- sorting ----
	double sS[2], sM[2], sL[2];
	long long cS[2], cM[2], cL[2];
	
	benchSort(REC_S, sS, cS);
	benchSort(REC_M, sM, cM);
	benchSort(REC_L, sL, cL);
	
	tableHead("4. SORTING", "microseconds for the whole array");
	row("merge sort", sS[0], sM[0], sL[0]);
	row("quick sort", sS[1], sM[1], sL[1]);
	
	cout<<"\n  comparisons counted:\n";
	cout<<"  "<<left<<setw(26)<<"merge sort"<<right
	         <<setw(12)<<cS[0]<<setw(12)<<cM[0]<<setw(12)<<cL[0]<<"\n";
	cout<<"  "<<left<<setw(26)<<"quick sort"<<right
	         <<setw(12)<<cS[1]<<setw(12)<<cM[1]<<setw(12)<<cL[1]<<"\n";
	
	// ---- searching ----
	double bS[2], bM[2], bL[2];
	
	benchSearch(REC_S, bS);
	benchSearch(REC_M, bM);
	benchSearch(REC_L, bL);
	
	tableHead("5. SEARCHING", "nanoseconds per lookup");
	row("binary search", bS[0], bM[0], bL[0]);
	row("linear search", bS[1], bM[1], bL[1]);
	
	// ---- growth check ----
	cout<<"\n6. GROWTH CHECK   (medium -> large, so 5x the locations"
	           " and 5x the records)\n";
	cout<<"  "<<left<<setw(26)<<"operation"<<right
	         <<setw(16)<<"measured"<<setw(16)<<"Big-O says"<<"\n";
	cout<<"  "<<string(70, '-')<<"\n";
	
	// V goes 200 -> 1000, so V^2 goes up 25 times
	growth("BFS            O(V^2)", gM[0], gL[0], 25.0);
	growth("DFS components O(V^2)", gM[1], gL[1], 25.0);
	growth("Dijkstra       O(V^2)", gM[2], gL[2], 25.0);
	
	// n goes 2000 -> 10000, so log2 n goes from about 11 to about 13.3
	growth("heap insert    O(log n)", hM[0], hL[0], 13.3 / 11.0);
	growth("heap extract   O(log n)", hM[1], hL[1], 13.3 / 11.0);
	growth("AVL search     O(log n)", aM[1], aL[1], 13.3 / 11.0);
	
	// n log n goes from 2000*11 to 10000*13.3, so about 6 times
	growth("merge sort     O(n log n)", sM[0], sL[0], (10000.0 * 13.3) / (2000.0 * 11.0));
	growth("quick sort     O(n log n)", sM[1], sL[1], (10000.0 * 13.3) / (2000.0 * 11.0));
	
	// a linear scan grows straight with n, binary search barely moves
	growth("linear search  O(n)", bM[1], bL[1], 5.0);
	growth("binary search  O(log n)", bM[0], bL[0], 13.3 / 11.0);
	
	cout<<"\n  Note: timings move a little between runs. The shape of the\n";
	cout<<"  growth is what matters, not the exact number.\n";
	cout<<"==================================================================\n\n";
}

#endif
