#ifndef GRAPH_H
#define GRAPH_H

#include "Structures.h"
#include "queue.h"
#include "stack.h"

class Graph {
private:
    int n;
    Edge* mat;
    bool* closed;

    void dfsVisit(int u, Mode m, int comp[], int id) const {
        comp[u] = id;
        for (int v = 0; v < n; v++) {
            if (comp[v] == -1 && cost(u, v, m) >= 0) {
                dfsVisit(v, m, comp, id);
            }
        }
    }

public:
    Graph(int vertices) {
        n = vertices;
        mat = new Edge[n * n];
        closed = new bool[n];

        for (int i = 0; i < n * n; i++) {
            mat[i] = Edge{false, 0, 0, OPEN};
        }
        for (int i = 0; i < n; i++) {
            closed[i] = false;
        }
    }

    ~Graph() {
        delete[] mat;
        delete[] closed;
    }

    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    int size() const {
        return n;
    }

    const Edge& edge(int u, int v) const {
        return mat[u * n + v];
    }

    bool addEdge(int u, int v, int dist, int cap) {
        if (u < 0 || v < 0 || u >= n || v >= n || u == v) return false;
        if (dist <= 0 || cap <= 0 || mat[u * n + v].exists) return false;

        mat[u * n + v] = Edge{true, dist, cap, OPEN};
        mat[v * n + u] = Edge{true, dist, cap, OPEN};
        return true;
    }

    bool setStatus(int u, int v, Status s) {
        if (u < 0 || v < 0 || u >= n || v >= n || !mat[u * n + v].exists) {
            return false;
        }
        mat[u * n + v].status = s;
        mat[v * n + u].status = s;
        return true;
    }

    void setClosed(int v, bool c) {
        if (v >= 0 && v < n) {
            closed[v] = c;
        }
    }

    bool canPass(int v, Mode m) const {
        return !(m == EVACUEE && closed[v]);
    }

    int cost(int u, int v, Mode m) const {
        const Edge& e = mat[u * n + v];
        if (!e.exists || e.status == BLOCKED) return -1;
        if (e.status == HAZARDOUS) return (m == RESCUE) ? e.dist * 3 : -1;
        if (e.status == CONGESTED) return e.dist * 2;
        return e.dist;
    }

    int bfs(int src, Mode m, int hops[], int parent[], int order[]) const {
        for (int i = 0; i < n; i++) {
            hops[i] = -1;
            parent[i] = -1;
        }

        queue<int> q(n > 0 ? n : 1);
        int visited = 0;
        hops[src] = 0;
        q.enqueue(src);

        while (!q.isEmpty()) {
            int u;
            q.dequeue(u);
            order[visited++] = u;

            if (u != src && !canPass(u, m)) continue;

            for (int v = 0; v < n; v++) {
                if (hops[v] == -1 && cost(u, v, m) >= 0) {
                    hops[v] = hops[u] + 1;
                    parent[v] = u;
                    q.enqueue(v);
                }
            }
        }
        return visited;
    }

    int components(Mode m, int comp[]) const {
        for (int i = 0; i < n; i++) {
            comp[i] = canPass(i, m) ? -1 : -2;
        }
        int id = 0;
        for (int u = 0; u < n; u++) {
            if (comp[u] == -1) {
                dfsVisit(u, m, comp, id++);
            }
        }
        return id;
    }

    void dijkstra(int src, Mode m, int dist[], int parent[]) const {
        bool* done = new bool[n];
        for (int i = 0; i < n; i++) {
            dist[i] = INF;
            parent[i] = -1;
            done[i] = false;
        }
        dist[src] = 0;

        for (int k = 0; k < n; k++) {
            int u = -1;
            for (int i = 0; i < n; i++) {
                if (!done[i] && dist[i] < INF && (u == -1 || dist[i] < dist[u])) {
                    u = i;
                }
            }
            if (u == -1) break;

            done[u] = true;
            if (u != src && !canPass(u, m)) continue;

            for (int v = 0; v < n; v++) {
                if (done[v]) continue;
                int c = cost(u, v, m);
                if (c >= 0 && dist[u] + c < dist[v]) {
                    dist[v] = dist[u] + c;
                    parent[v] = u;
                }
            }
        }
        delete[] done;
    }

    int buildpath(int src, int dst, const int parent[], int out[], int maxLen) const {
        Stack<int> st;
        for (int v = dst; v != -1; v = parent[v]) {
            st.push(v);
        }

        int len = 0, x;
        while (st.pop(x)) {
            if (len < maxLen) {
                out[len++] = x;
            }
        }
        if (len == 0 || out[0] != src) return 0;
        return len;
    }
};

#endif
