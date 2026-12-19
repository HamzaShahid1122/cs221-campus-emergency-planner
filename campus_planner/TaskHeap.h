#ifndef TASKHEAP_H
#define TASKHEAP_H

#include "Structures.h"

using namespace std;

/*
  TASK HEAP   binary MAX heap, the queue of waiting emergencies

  heap[] holds incident INDEXES, not copies, plus a read only pointer
  to the Planner's inc[] array, so there is only one copy of a record.

  pos[incident] = its slot in heap[], or -1 if it is not in the heap.
  That makes "where is this task" O(1), so update and remove are
  O(log n) instead of scanning the heap in O(n).

  PRIORITY RULE: severity, then people affected, then earliest report.
  Not severity x people, or 200 minor injuries would tie with 40
  people in a fire. Real triage sorts by severity first.
*/

class TaskHeap
{
	private:
		int *heap;                   // heap[slot] = incident index
		int *pos;                    // pos[incident] = slot, or -1
		int count;
		int capacity;
		const Incident *inc;         // read only
		
		// Every swap goes through here, so pos[] can never drift
		void swapNodes(int i, int j)
		{
			int temp = heap[i];
			heap[i] = heap[j];
			heap[j] = temp;
			
			pos[heap[i]] = i;
			pos[heap[j]] = j;
		}
		
		// Climb while more urgent than the parent, (i-1)/2. O(log n).
		void siftUp(int i)
		{
			while (i > 0)
			{
				int parent = (i - 1) / 2;
				
				if (!higher(heap[i], heap[parent]))
				{
					break;
				}
				
				swapNodes(i, parent);
				i = parent;
			}
		}
		
		// Sink while a child is more urgent. Children are 2i+1, 2i+2.
		void siftDown(int i)
		{
			while (true)
			{
				int left = 2 * i + 1;
				int right = 2 * i + 2;
				int best = i;
				
				if (left < count && higher(heap[left], heap[best]))
				{
					best = left;
				}
				
				if (right < count && higher(heap[right], heap[best]))
				{
					best = right;
				}
				
				if (best == i)
				{
					break;
				}
				
				swapNodes(i, best);
				i = best;
			}
		}
		
	public:
		// It needs inc[] to read severity, people and time. Never writes.
		TaskHeap(const Incident *incidents, int cap)
		{
			inc = incidents;
			capacity = cap;
			count = 0;
			
			heap = new int[capacity];
			pos = new int[capacity];
			
			for (int i = 0; i < capacity; i++)
			{
				heap[i] = -1;
				pos[i] = -1;
			}
		}
		
		~TaskHeap()
		{
			delete[] heap;
			delete[] pos;
		}
		
		// No copying: both copies would delete the same arrays
		TaskHeap(const TaskHeap &) = delete;
		TaskHeap &operator=(const TaskHeap &) = delete;
		
		// THE PRIORITY RULE. This one function orders the whole heap.
		bool higher(int a, int b) const
		{
			const Incident &x = inc[a];
			const Incident &y = inc[b];
			
			if (x.severity != y.severity)
			{
				return x.severity > y.severity;
			}
			
			if (x.people != y.people)
			{
				return x.people > y.people;
			}
			
			return x.time < y.time;          // the older report goes first
		}
		
		bool isEmpty() const { return count == 0; }
		bool isFull() const  { return count == capacity; }
		int getSize() const  { return count; }
		
		// O(1), thanks to pos[]
		bool contains(int idx) const
		{
			return idx >= 0 && idx < capacity && pos[idx] != -1;
		}
		
		// Which incident is in a slot. Used by showHeap().
		int at(int slot) const
		{
			return slot >= 0 && slot < count ? heap[slot] : -1;
		}
		
		/* ==========================================================
		   THE HEAP OPERATIONS
		   ========================================================== */
		
		// Goes in the first free slot at the bottom, which keeps the
		// tree complete, then climbs. O(log n).
		bool insert(int idx)
		{
			if (idx < 0 || idx >= capacity || isFull() || contains(idx))
			{
				return false;
			}
			
			heap[count] = idx;
			pos[idx] = count;
			count++;
			
			siftUp(count - 1);
			
			return true;
		}
		
		// The most urgent task is always slot 0. O(1).
		bool peek(int &idx) const
		{
			if (isEmpty())
			{
				return false;
			}
			
			idx = heap[0];
			
			return true;
		}
		
		// Take the root, bring the last item up, shrink, sink it. O(log n).
		bool extractMax(int &idx)
		{
			if (isEmpty())
			{
				return false;
			}
			
			idx = heap[0];
			
			swapNodes(0, count - 1);
			count--;
			pos[idx] = -1;
			
			if (count > 0)
			{
				siftDown(0);
			}
			
			return true;
		}
		
		// Remove from the MIDDLE, for a manual assignment. O(log n).
		bool remove(int idx)
		{
			if (!contains(idx))
			{
				return false;
			}
			
			int slot = pos[idx];
			
			swapNodes(slot, count - 1);
			count--;
			pos[idx] = -1;
			
			// the old last item landed here and can belong either way
			if (slot < count)
			{
				int moved = heap[slot];
				
				siftUp(slot);
				siftDown(pos[moved]);
			}
			
			return true;
		}
		
		// Severity or people changed, so try both directions. Only one
		// of the two actually moves it. O(log n).
		bool update(int idx)
		{
			if (!contains(idx))
			{
				return false;
			}
			
			siftUp(pos[idx]);
			siftDown(pos[idx]);
			
			return true;
		}
		
		// Floyd's build-heap: load everything, then sift down from the
		// last internal node. O(n), beats n inserts at O(n log n).
		void build(const int list[], int n)
		{
			clear();
			
			for (int i = 0; i < n && count < capacity; i++)
			{
				int idx = list[i];
				
				if (idx < 0 || idx >= capacity || pos[idx] != -1)
				{
					continue;            // out of range, or listed twice
				}
				
				heap[count] = idx;
				pos[idx] = count;
				count++;
			}
			
			// the second half is all leaves, they need no work
			for (int i = count / 2 - 1; i >= 0; i--)
			{
				siftDown(i);
			}
		}
		
		void clear()
		{
			for (int i = 0; i < count; i++)
			{
				pos[heap[i]] = -1;
			}
			
			count = 0;
		}
		
		// Every parent beats its children, and pos[] still points right
		bool isValid() const
		{
			for (int i = 0; i < count; i++)
			{
				if (pos[heap[i]] != i)
				{
					return false;
				}
				
				int left = 2 * i + 1;
				int right = 2 * i + 2;
				
				if (left < count && higher(heap[left], heap[i]))
				{
					return false;
				}
				
				if (right < count && higher(heap[right], heap[i]))
				{
					return false;
				}
			}
			
			return true;
		}
};

#endif
