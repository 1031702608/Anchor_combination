#pragma once
#include <vector>
#include <unordered_map>
#include <utility>
#include <stdexcept>
#include <algorithm>
#include "Graph.h"
// ===== pair<int,int> 哈希和相等比较 =====
struct PairHash_1 {
    inline size_t operator()(const std::pair<int, int>& p) const noexcept {
        return ((size_t)p.first << 32) ^ (size_t)p.second;
    }
};

struct PairEqual_1 {
    inline bool operator()(const std::pair<int, int>& a, const std::pair<int, int>& b) const noexcept {
        return a.first == b.first && a.second == b.second;
    }
};

//struct PairHash {
//    template <class T1, class T2>
//    std::size_t operator () (const std::pair<T1, T2>& p) const {
//        // 使用标准库的哈希函数
//        const std::size_t prime1 = 2654435761u; // 一个大质数
//        const std::size_t prime2 = 2246822519u; // 另一个大质数
//        std::size_t h1 = std::hash<T1>{}(p.first);
//        std::size_t h2 = std::hash<T2>{}(p.second);
//        return h1 * prime1 ^ h2 * prime2;
//    }
//};
//
//// 自定义相等性比较函数
//struct PairEqual {
//    template <class T1, class T2>
//    bool operator () (const std::pair<T1, T2>& lhs, const std::pair<T1, T2>& rhs) const {
//        return lhs.first == rhs.first && lhs.second == rhs.second;
//    }
//};

struct NeighborInfo {
    int start;   // 邻居数组起始地址
    int degree;   // 邻居个数
};

// key: 节点ID（int），value: 邻居信息（NeighborInfo）

// 插入一个节点的邻居信息




//auto total_time = 0;
// ===== 子图类 =====
class component {
private:
    int n = 0;                       // 节点数，必须 >= 最大节点编号 + 1
    //std::unordered_map<int, NeighborInfo> neighbor_map; //存储该节点的邻居在表中起始位置
    //std::vector<int> adj_all;         // CSR 邻接表
    //bool built = false;               // 是否已构建CSR
    

public:
    int k = 0;  // 子图trussness值

    // 边表: (u,v) -> 边编号，正反都存
    std::unordered_map<int, vector<int>> neighbors_map;
    //std::unordered_map<int, std::unordered_set<int>> neighbors_hashmap;
    std::unordered_map<std::pair<int, int>, int, PairHash, PairEqual> edge;  //存储所有边 <边,eid>
    vector<int> edge2;  //trussness小于等于k的边id
    std::unordered_set<std::pair<int, int>,PairHash> edge3;//存储trussness==k的边
    //vector<std::pair<int, int>,PairHash> edge3;
    //vector<int> edge3_id;
    //std::unordered_map<int, int> hsup;//存储edge3边的hsupport  <edgeid, support> 
   

public:
    // ===== 构造函数 =====
    component(int max_node_id = 0, int k_ = 0) : n(max_node_id + 1), k(k_) {}

    // ===== 重置子图 =====
    void resize(int max_node_id, int k_) {
        n = max_node_id + 1;
        k = k_;
       // built = false;
        edge.clear();
        edge3.clear();
        //offset.clear();
        //adj_all.clear();
    }

    // ===== 添加边，正反都存 =====
    void add_edge(int u, int v, int edge_id) {
        if (u < 0 || v < 0 || u >= n || v >= n) return;
        //if (edge_id == 0) cout << 0 << endl;
        edge[{u, v}] = edge_id;
        edge[{v, u}] = edge_id;
        neighbors_map[u].push_back(v);
        neighbors_map[v].push_back(u);
        //neighbors_hashmap[u].insert(v);
        //neighbors_hashmap[v].insert(u);
    }

    // ===== 构建CSR结构 =====
    //void build() {
    //    if (built) return;

    //    // 统计每个节点的度
    //    auto start = std::chrono::high_resolution_clock::now();
    //    std::vector<int> deg(n, 0);
    //    for (auto& kv : edge) {
    //        deg[kv.first.first]++;
    //    }
    //    auto end = std::chrono::high_resolution_clock::now();
    //    total_time = total_time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    //    // 构建偏移表
    //   
    //    std::vector<int> offset;          // CSR 偏移表
    //    offset.resize(n + 1);
    //    offset[0] = 0;
    //    for (int i = 1; i <= n; ++i)
    //    {
    //        offset[i] = offset[i - 1] + deg[i - 1];
    //    }
    //   

    //    for (int i = 0; i < n; ++i)
    //    {
    //        if (deg[i] != 0)
    //        {
    //            NeighborInfo neig;
    //            neig.degree = deg[i];
    //            neig.start = offset[i];
    //            neighbor_map[i] = neig;
    //        }
    //    }
    //   
    //    // 分配邻接表空间
    //    adj_all.resize(offset[n]);
    //    std::vector<int> cur = offset;


    //    
    //    // 填充邻居信息
    //    for (auto& kv : edge) {
    //        int u = kv.first.first;
    //        int v = kv.first.second;
    //        adj_all[cur[u]++] = v;
    //    }
    //    
    //    built = true;
    //}

    // ===== 获取节点邻居 =====
    inline const std::vector<int>& neighbors(int u) const {
        auto it = neighbors_map.find(u);
        static const std::vector<int> empty_neighbors;
        if (it == neighbors_map.end()) return empty_neighbors;
        //int start = it->second.start;
        //int deg = it->second.degree;
        return it->second;
    }



    // ===== 获取节点/边数量 =====
    int num_nodes() const { return n; }
    int num_edges() const { return (int)edge.size() / 2; } // 正反各存一份

    // ===== 是否存在边 =====
    bool has_edge(int u, int v) const {
        return edge.find({ u,v }) != edge.end();
    }

    // ===== 获取边编号，不存在返回-1 =====
    int edge_id(int u, int v) const {
        auto it = edge.find({ u,v });
        return it == edge.end() ? -1 : it->second;
    }

    /*inline void add_neighbor_info(int node_id, int start_ptr, int degree) {
        neighbor_map[node_id] = { start_ptr, degree };
    }*/

    // O(1) 查找节点邻居信息
   /* inline NeighborInfo* get_neighbor_info(int node_id) {
        auto it = neighbor_map.find(node_id);
        if (it != neighbor_map.end()) return &it->second;
        return nullptr;
    }*/
    // ===== 清空子图 =====
    void clear() {
        edge.clear();
        edge3.clear();
        //offset.clear();
        //adj_all.clear();
        //built = false;
        n = 0;
        k = 0;
    }
};



#include <cstddef>

// ======== 高性能线程局部缓冲池 ========

class BufferPool {
public:
    // 每线程独立缓冲区
    thread_local static std::vector<char> visited_buf;
    thread_local static std::vector<char> discard_buf;
    thread_local static std::vector<int>  support_buf;

    // 分配或清零
    static inline void prepare(size_t size) {
        if (visited_buf.size() < size) visited_buf.resize(size, 0);
        else std::fill(visited_buf.begin(), visited_buf.end(), 0);

        if (discard_buf.size() < size) discard_buf.resize(size, 0);
        else std::fill(discard_buf.begin(), discard_buf.end(), 0);

        if (support_buf.size() < size) support_buf.resize(size, 0);
        else std::fill(support_buf.begin(), support_buf.end(), 0);
    }

    // 获取指针，可以直接访问 visited_ptr[i] = 1 / 0
    static inline char* visited() { return visited_buf.data(); }
    static inline char* discard() { return discard_buf.data(); }
    static inline int* support() { return support_buf.data(); }

    static inline size_t size() { return visited_buf.size(); }
};

// 定义线程局部变量
thread_local std::vector<char> BufferPool::visited_buf;
thread_local std::vector<char> BufferPool::discard_buf;
thread_local std::vector<int>  BufferPool::support_buf;