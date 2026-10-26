#pragma once
#include "common/Diagnostics.h"

// 图数据、基础 truss 分解及独立 anchored truss 精确评分。
// 两种输入保持相同边编号规则：按读入顺序编号，邻接表保留插入顺序。
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <vector>
#include <map>
#include <queue>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <string.h>
#include <chrono>
#include <unordered_set>
#include <unordered_map>
#include <climits>
#include <math.h>
#include <cstring>

using namespace std;

#ifndef TEST_GRAPH_H
#define TEST_GRAPH_H
struct PairHash {
    template <class T1, class T2>
    std::size_t operator () (const std::pair<T1, T2>& p) const {

        const std::size_t prime1 = 2654435761u;
        const std::size_t prime2 = 2246822519u;
        std::size_t h1 = std::hash<T1>{}(p.first);
        std::size_t h2 = std::hash<T2>{}(p.second);
        return h1 * prime1 ^ h2 * prime2;
    }
};

struct PairEqual {
    template <class T1, class T2>
    bool operator () (const std::pair<T1, T2>& lhs, const std::pair<T1, T2>& rhs) const {
        return lhs.first == rhs.first && lhs.second == rhs.second;
    }
};

// edge 同时存储两个端点方向；edge2 每条边只存一次。
class Graph {
public:
    vector<vector<int>> neighbor;
    unordered_map<pair<int, int>, int,PairHash,PairEqual> edge;
    int n, m;
    int maxsup;
    vector<int> sup, trussness;
    int maxTrussness;
    vector<vector<int>> Truss_Table;
    vector<pair<int, int>> edge2;
    vector<std::unordered_set<int>> neighbor_hash;

    unordered_map<pair<int, int>, vector<int>, PairHash, PairEqual> common_neighbor;
    // 与公共邻居同序的三角形侧边 ID；图初始化后只读，精确评分和释放后端共用。
    vector<vector<pair<int, int>>> triangle_sides;
    int vertex_number;

public:
    Graph() {

        maxsup = 0;
        maxTrussness = 0;
        m = 0;
        n = 0;
    }

    // 初始化入口直接读取文件，再计算 support、trussness 与公共邻居。
    void Init_Graph(char* data_set)
    {
        BuildGraph(data_set);

        auto start_SLA = std::chrono::high_resolution_clock::now();
        sup_calculation();

        caculation_Trussness();

         common();
         auto end_SLA = std::chrono::high_resolution_clock::now();
        cout << "init time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;

    }

    // 交换入口先解析边列表，再按同样的分解流程构造图。
    void Init_Graph(const vector<pair<int, int>>& edges)
    {
        BuildGraph(edges);
        sup_calculation();

        caculation_Trussness();

        common();

    }

    // 自环和重边不编号；edge2 预分配后必须缩到实际边数。
    void BuildGraph(const vector<pair<int, int>>& edges)
    {
        cout << "reading graph....." << endl;
        int f = 0;

        for (f = 0; f < edges.size(); f++)
        {
            int a = edges[f].first;
            int b = edges[f].second;
            if (a > n) n = a;
            if (b > n) n = b;
            ++m;
        }
        f = 0;
        neighbor.resize(n + 1);
        edge2.resize(m);
        neighbor_hash.resize(n + 1);
        m = 0;
        vertex_number = 0;

        vector<bool> exist(n + 1, false);

        for (f = 0; f < edges.size(); f++)
        {
            int a = edges[f].first;
            int b = edges[f].second;
            add_input_edge(a, b, exist);
        }

        if (edge2.size() > m)
        {
            edge2.erase(edge2.begin() + m, edge2.end());
        }

        trussness.resize(m);
        sup.resize(m);

        cout << "finishing reading!" << endl;
    }

    // 文件先扫描顶点范围与容量，再按原始行顺序建立无重边图。
    void BuildGraph(char* data_set)
    {
        cout << "reading graph....." << endl;
        FILE* f = fopen(data_set, "r");
        int a, b;
        vertex_number = 0;

        while (fscanf(f, "%d %d", &a, &b) != EOF) {
            if (a > n) n = a;
            if (b > n) n = b;
            ++m;
        }
        rewind(f);
        neighbor.resize(n + 1);

        neighbor_hash.resize(n + 1);
        edge2.resize(m);
        m = 0;

        vector<bool> exist(n + 1, false);

        while (fscanf(f, "%d %d", &a, &b) != EOF) {
            add_input_edge(a, b, exist);
        }
        if (edge2.size() > m)
        {
            edge2.erase(edge2.begin() + m, edge2.end());
        }

        trussness.resize(m);
        sup.resize(m);
        fclose(f);
        cout << "finishing reading!" << endl;
    }

    // 每条无向边只统计一次：support 等于它所在的三角形数。
    void sup_calculation()
    {
        cout << "support is caculating!" << endl;
        for (int i = 0; i <= n; ++i)
        {

            for (int j = 0; j < neighbor[i].size(); ++j) {
                int w = neighbor[i][j];
                if (i > w)
                {
                    int eid = edge[pair<int, int>(i, w)];
                    sup[eid] = 0;

                    int u = neighbor[i].size() > neighbor[w].size() ? i : w;
                    int v = neighbor[i].size() > neighbor[w].size() ? w : i;

                    for (int k = 0; k < neighbor[v].size(); ++k)
                    {
                        if (neighbor_hash[u].count(neighbor[v][k]))

                            sup[eid]++;
                    }
                    if (sup[eid] > maxsup)
                        maxsup = sup[eid];
                }
            }
        }
        cout << "caculating finished!" << endl;

    }

    // 在 support 与邻接表副本上剥离；anchor 不进入删除队列。
    // 队列允许旧条目，del 检查防止同一条边重复处理。
    vector<int> computetruss(const vector<int>& anchored_edges)

    {

        vector<int> supbuffer = sup;
        vector<int> truss(m);
        // 唯一调用方已规范化并检查锚边编号；内层循环直接按边 ID 查标记。
        vector<unsigned char> anchored(m, 0);
        for (int e : anchored_edges) anchored[e] = 1;

        vector<vector<int>> bin(maxsup + 1);

        vector<std::unordered_set<int>> neig = neighbor_hash;

        for (int i = 0; i < m; ++i)
        {
            if (!anchored[i])
                bin[supbuffer[i]].push_back(i);
        }

        vector<bool> del(m, false);
        for (int i = 0; i <= maxsup; ++i) {
            for (int j = 0; j < bin[i].size(); ++j) {
                int eid = bin[i][j];
                if (del[eid]) continue;
                truss[eid] = i + 2;

                del[eid] = true;
                int x = edge2[eid].first;
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size()) {
                    int t = x;
                    x = y;
                    y = t;
                }
                for (auto iter = neig[y].begin(); iter != neig[y].end(); ++iter)
                {
                    int w = *iter;
                    int e = edge[pair<int, int>(y, w)];
                    if (del[e] == true) continue;
                    if (neig[x].find(w) != neig[x].end())
                    {
                        e = edge[pair<int, int>(x, w)];
                        if (del[e] == true) continue;
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            if (!anchored[e])
                                bin[supbuffer[e]].push_back(e);
                        }
                        e = edge[pair<int, int>(y, w)];
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            if (!anchored[e])
                                bin[supbuffer[e]].push_back(e);
                        }
                    }
                }
                neig[x].erase(y);
                neig[y].erase(x);
            }

        }


        return truss;
    }

    // 无 anchor 的基础分解，同时建立按 trussness 分桶的 Truss_Table。
    void caculation_Trussness()

    {
        cout << "trussness is caculating!" << endl;
        vector<vector<int>> Trussness_Table(maxsup + 3);

        vector<int> supbuffer = sup;

        vector<vector<int>> bin(maxsup + 1);

        // 基础分解只读邻接表，删除状态由 del 维护，无需复制整张图。
        const auto& neig = neighbor_hash;

        for (int i = 0; i < m; ++i)
            bin[supbuffer[i]].push_back(i);

        vector<bool> del(m, false);
        for (int i = 0; i <= maxsup; ++i) {
            for (int j = 0; j < bin[i].size(); ++j) {
                int eid = bin[i][j];
                if (del[eid]) continue;
                trussness[eid] = i + 2;
                Trussness_Table[i + 2].push_back(eid);
                maxTrussness = max(maxTrussness, trussness[eid]);

                del[eid] = true;
                int x = edge2[eid].first;
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size()) {
                    int t = x;
                    x = y;
                    y = t;
                }

                for (auto iter = neig[y].begin(); iter != neig[y].end(); ++iter)
                {
                    int w = *iter;
                    int e = edge[pair<int, int>(y, w)];
                    if (del[e] == true) continue;
                    if (neig[x].find(w) != neig[x].end())
                    {

                        e = edge[pair<int, int>(x, w)];
                        if (del[e] == true) continue;
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            bin[supbuffer[e]].push_back(e);
                        }
                        e = edge[pair<int, int>(y, w)];
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            bin[supbuffer[e]].push_back(e);
                        }
                    }
                }

            }

        }
        cout << "caculating finished!" << endl;
        Truss_Table = std::move(Trussness_Table);
    }

    // 双向保存公共邻居，沿原哈希遍历顺序写入；后续候选顺序依赖该顺序。
    void common() {

        common_neighbor.reserve(m * 2);
        triangle_sides.assign(m, {});

        for (int i = 0; i < m; i++) {
            int x = edge2[i].first;
            int y = edge2[i].second;

            const auto& A = neighbor_hash[x];
            const auto& B = neighbor_hash[y];
            const auto& small = (A.size() < B.size()) ? A : B;
            const auto& big = (A.size() < B.size()) ? B : A;

           auto& vec_xy = common_neighbor[{x, y}];
           auto& vec_yx = common_neighbor[{y, x}];

            vec_xy.clear();
            vec_yx.clear();
            auto& sides = triangle_sides[i];
            sides.reserve(sup[i]);

            for (int w : small) {
                if (big.find(w) != big.end()) {
                    vec_xy.push_back(w);
                    vec_yx.push_back(w);
                    sides.emplace_back(edge.at({x, w}), edge.at({y, w}));
                }
            }
        }
    }

private:
    // 两种输入共用插边过程。a/b 引用保留文件读取局部变量的原更新行为。
    // 跳过自环和重边，其余边按首次出现顺序编号；不排序邻接表。
    void add_input_edge(int& a, int& b, vector<bool>& exist) {
        if (a == b) return;
        if (a < b)
        {
            int t = a;
            a = b;
            b = t;
        }
        if (edge.find(pair<int, int>(a, b)) == edge.end())
        {
            if (exist[a] == false)
            {
                vertex_number++;
                exist[a] = true;
            }
            if (exist[b] == false)
            {
                vertex_number++;
                exist[b] = true;
            }

            neighbor_hash[a].insert(b);
            neighbor_hash[b].insert(a);

            neighbor[a].push_back(b);
            neighbor[b].push_back(a);
            edge2[m] = pair<int, int>(a, b);
            edge[pair<int, int>(a, b)] = m;
            edge[pair<int, int>(b, a)] = m++;
        }
    }
};

using u32 = uint32_t;

struct TriKey {
    u32 a, b, c;
    TriKey() = default;

    TriKey(u32 x, u32 y, u32 z) {

        u32 arr[3] = { x, y, z };
        sort(arr, arr + 3);
        a = arr[0]; b = arr[1]; c = arr[2];
    }

    bool operator==(const TriKey& o) const {
        return a == o.a && b == o.b && c == o.c;
    }
};

struct TriHash {
    size_t operator()(const TriKey& k) const noexcept {
        size_t h1 = std::hash<u32>()(k.a);
        size_t h2 = std::hash<u32>()(k.b);
        size_t h3 = std::hash<u32>()(k.c);

        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};

// 单 anchor 搜索只查询三角形是否已处理，不读取编号或遍历集合。
// TriKey 规范化三个顶点；集合只用于判重，不参与候选遍历。
class TriangleSet {
public:
    explicit TriangleSet(size_t expected_tris = 0) {
        triangles_.reserve(expected_tris * 2);
    }

    void insert(u32 u, u32 v, u32 w) {
        triangles_.insert(TriKey(u, v, w));
    }

    bool exists(u32 u, u32 v, u32 w) const {
        return triangles_.find(TriKey(u, v, w)) != triangles_.end();
    }

    void clear() {
        triangles_.clear();
    }

private:
    std::unordered_set<TriKey, TriHash> triangles_;
};

// 各 OpenMP 线程拥有独立标记数组；新任务通过递增标记复用数组。
class Marks {
public:

    thread_local static std::vector<long int> ifexist;
    thread_local static std::vector<int> s;
    thread_local static std::vector<long int> discard;
    thread_local static std::vector<long int> visited;
    // 同步 suv 的实际插入/删除，不能用 visited/discard 推断成员资格。
    thread_local static std::vector<long int> suv_membership;
    static bool in_suv(int edge) { return suv_membership[edge] == visited_mark; }
    thread_local static std::vector<long int> used_to_suv;
    thread_local static std::vector<long int> proccessed;

    thread_local static long int ifexist_mark;

    thread_local static long int discard_mark;
    thread_local static long int visited_mark;
    thread_local static long int used_to_suv_mark;
    thread_local static long int proccessed_mark;

    // 每个工作线程独立清空标记；support 缓冲随图扩容，搜索仍按原时机覆盖所用位置。
    static void init(int size) {
        ifexist.assign(size, 0);

        discard.assign(size, 0);
        visited.assign(size, 0);
        suv_membership.assign(size, 0);
        used_to_suv.assign(size, 0);
        proccessed.assign(size, 0);
        s.resize(size);
        ifexist_mark = 1;

        discard_mark = 1;
        visited_mark = 1;
        used_to_suv_mark = 1;
        proccessed_mark = 1;
    }

};

#endif

#include <utility>
#include <stdexcept>

// hull component 的局部边表。edge 保存双向映射，edge2 保存相关边 ID，
// edge3 保存 trussness 等于 k 的核心边；邻居顺序沿用发现顺序。
class component {
private:
    int n = 0;

public:
    int k = 0;

    std::unordered_map<int, vector<int>> neighbors_map;

    std::unordered_map<std::pair<int, int>, int, PairHash, PairEqual> edge;
    vector<int> edge2;
    std::unordered_set<std::pair<int, int>,PairHash> edge3;

public:

    component(int max_node_id = 0, int k_ = 0) : n(max_node_id + 1), k(k_) {}

    // 建立分量时设置顶点上界与 k；保留原有容器复用语义。
    void resize(int max_node_id, int k_) {
        n = max_node_id + 1;
        k = k_;

        edge.clear();
        edge3.clear();

    }

    // 两个方向同时入表；邻居 push_back 的先后顺序不可改变。
    void add_edge(int u, int v, int edge_id) {
        if (u < 0 || v < 0 || u >= n || v >= n) return;

        edge[{u, v}] = edge_id;
        edge[{v, u}] = edge_id;
        neighbors_map[u].push_back(v);
        neighbors_map[v].push_back(u);

    }

    // 不在该分量中的顶点返回共享空表，不插入新顶点。
    inline const std::vector<int>& neighbors(int u) const {
        auto it = neighbors_map.find(u);
        static const std::vector<int> empty_neighbors;
        if (it == neighbors_map.end()) return empty_neighbors;

        return it->second;
    }

};

#include <cstddef>
