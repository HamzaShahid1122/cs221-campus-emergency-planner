#ifndef SORTING_H
#define SORTING_H

using namespace std;

/*
  SORTING AND SEARCHING

  Two sorts written by hand, plus binary search. Each sort counts its
  comparisons so the two can be compared in the report.

  "before(a, b)" is a small function we pass in that answers "should a
  come first?", so one sort serves every report without changing.

  merge sort -> always O(n log n), stable, needs an extra array
  quick sort -> O(n log n) average, in place, O(n^2) worst case
*/

/* ==========================================================
   MERGE SORT
   ========================================================== */

// Joins two sorted neighbours a[lo..mid] and a[mid+1..hi] into one run
template <typename T>
void mergeRange(T a[], T tmp[], int lo, int mid, int hi,
                bool (*before)(const T &, const T &), long long &comps)
{
	int i = lo, j = mid + 1, k = lo;
	
	while (i <= mid && j <= hi)
	{
		comps++;
		
		// take the right one only if it is STRICTLY before, so on a
		// tie the left one goes first -> merge sort is stable
		if (before(a[j], a[i]))
		{
			tmp[k++] = a[j++];
		}
		else
		{
			tmp[k++] = a[i++];
		}
	}
	
	// one half ran out, copy the rest of the other
	while (i <= mid)
	{
		tmp[k++] = a[i++];
	}
	
	while (j <= hi)
	{
		tmp[k++] = a[j++];
	}
	
	for (int x = lo; x <= hi; x++)
	{
		a[x] = tmp[x];
	}
}

// Sort both halves, then merge. Stops at 0 or 1 element.
template <typename T>
void mergeSortRec(T a[], T tmp[], int lo, int hi,
                  bool (*before)(const T &, const T &), long long &comps)
{
	if (lo >= hi)
	{
		return;
	}
	
	int mid = lo + (hi - lo) / 2;        // written this way so it cannot overflow
	
	mergeSortRec(a, tmp, lo, mid, before, comps);
	mergeSortRec(a, tmp, mid + 1, hi, before, comps);
	mergeRange(a, tmp, lo, mid, hi, before, comps);
}

// The one the reports call. The helper array is made once, here.
template <typename T>
void mergeSort(T a[], int n, bool (*before)(const T &, const T &), long long &comps)
{
	if (n < 2)
	{
		return;
	}
	
	T *tmp = new T[n];
	
	mergeSortRec(a, tmp, 0, n - 1, before, comps);
	
	delete[] tmp;
}

// when we do not care about the comparison count
template <typename T>
void mergeSort(T a[], int n, bool (*before)(const T &, const T &))
{
	long long ignored = 0;
	mergeSort(a, n, before, ignored);
}

/* ==========================================================
   QUICK SORT
   ========================================================== */

template <typename T>
void swapItems(T &x, T &y)
{
	T t = x;
	x = y;
	y = t;
}

// Everything smaller than the pivot goes to the front, then the pivot
// drops into its final place and we return where it landed.
// We take the MIDDLE element: with the last one, already sorted data
// would give the O(n^2) worst case, and our reports often sort data
// that is nearly in order.
template <typename T>
int partition(T a[], int lo, int hi,
              bool (*before)(const T &, const T &), long long &comps)
{
	int mid = lo + (hi - lo) / 2;
	
	swapItems(a[mid], a[hi]);            // park the pivot at the end
	
	T pivot = a[hi];
	int i = lo - 1;                      // last slot of the "before pivot" part
	
	for (int j = lo; j < hi; j++)
	{
		comps++;
		
		if (before(a[j], pivot))
		{
			swapItems(a[++i], a[j]);
		}
	}
	
	swapItems(a[i + 1], a[hi]);          // pivot to its final position
	
	return i + 1;
}

// Sort each side of the pivot. The pivot itself is already in place.
template <typename T>
void quickSortRec(T a[], int lo, int hi,
                  bool (*before)(const T &, const T &), long long &comps)
{
	if (lo >= hi)
	{
		return;
	}
	
	int p = partition(a, lo, hi, before, comps);
	
	quickSortRec(a, lo, p - 1, before, comps);
	quickSortRec(a, p + 1, hi, before, comps);
}

// The one the reports call
template <typename T>
void quickSort(T a[], int n, bool (*before)(const T &, const T &), long long &comps)
{
	if (n < 2)
	{
		return;
	}
	
	quickSortRec(a, 0, n - 1, before, comps);
}

template <typename T>
void quickSort(T a[], int n, bool (*before)(const T &, const T &))
{
	long long ignored = 0;
	quickSort(a, n, before, ignored);
}

/* ==========================================================
   BINARY SEARCH
   ========================================================== */

// The array must ALREADY be sorted by the same key. Each step throws
// away half of what is left, so about log2(n) steps instead of n.
// keyOf pulls the key out of a record. Returns -1 if not found.
template <typename T>
int binarySearch(const T a[], int n, int key, int (*keyOf)(const T &))
{
	int lo = 0, hi = n - 1;
	
	while (lo <= hi)
	{
		int mid = lo + (hi - lo) / 2;
		int k = keyOf(a[mid]);
		
		if (k == key)
		{
			return mid;
		}
		
		if (k < key)
		{
			lo = mid + 1;
		}
		else
		{
			hi = mid - 1;
		}
	}
	
	return -1;
}

// Used by the tests, and to prove a printed report really is sorted
template <typename T>
bool isSorted(const T a[], int n, bool (*before)(const T &, const T &))
{
	for (int i = 1; i < n; i++)
	{
		if (before(a[i], a[i - 1]))
		{
			return false;
		}
	}
	
	return true;
}

#endif
