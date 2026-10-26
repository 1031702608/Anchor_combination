#pragma once

// 单 anchor 候选所需的图核：hull 分层、分量发现、支持上界与 follower 级联。

#ifndef TEST_ALGORITHMS_H
#define TEST_ALGORITHMS_H
#define _CRT_SECURE_NO_WARNINGS
#include "graph/Graph.h"
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <queue>
#include <utility>
#include <omp.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#define INF 1000000
using namespace std;

// 标记与临时 support 均为线程局部，任务之间只推进代号，不共享写状态。
thread_local std::vector<long int> Marks::ifexist;
thread_local std::vector<long int> Marks::discard;
thread_local std::vector<long int> Marks::visited;
thread_local std::vector<long int> Marks::suv_membership;
thread_local std::vector<long int> Marks::used_to_suv;
thread_local std::vector<long int> Marks::proccessed;
thread_local std::vector<int> Marks::s;

thread_local long int Marks::ifexist_mark = 1;
thread_local long int Marks::discard_mark = 1;
thread_local long int Marks::visited_mark = 1;
thread_local long int Marks::used_to_suv_mark = 1;
thread_local long int Marks::proccessed_mark = 1;

// 逐层剥离得到每条边的 (trussness, layer)，保留原哈希集合与队列遍历顺序。
vector<pair<int, int>> get_hull_pair(Graph& G)
{

    vector<pair<int, int>> res(G.m);

    vector<int> sup = G.sup;

    vector<bool> del(G.m, false);

    for (int k = 3; k <= G.Truss_Table.size(); k++)
    {

        std::unordered_set<int> K_hull;
        K_hull.insert(G.Truss_Table[k - 1].begin(), G.Truss_Table[k - 1].end());

        int layer = 1;

        while (K_hull.size() != 0)
        {

            queue<int> Q;

            for (auto iter = K_hull.begin(); iter != K_hull.end(); iter++)
            {

                if (sup[*iter] < k - 2)
                {
                    res[*iter].first = k - 1;
                    res[*iter].second = layer;
                    Q.push(*iter);
                }
            }

            while (Q.size() > 0)
            {
                int a = Q.front();
                K_hull.erase(a);
                del[a] = true;

                Q.pop();

                int x = G.edge2[a].first;
                int y = G.edge2[a].second;

                for (auto iter = G.common_neighbor[pair<int,int>(x,y)].begin(); iter != G.common_neighbor[pair<int, int>(x, y)].end(); iter++)
                {
                    int w = *iter;

                    int e1 = G.edge[pair<int, int>(x, w)];
                    if (del[e1] == true) continue;

                    {
                        int e2 = G.edge[pair<int, int>(y, w)];
                        if (del[e2] == true) continue;
                        sup[e2]--;

                        sup[e1]--;

                    }

                }

            }

            layer++;

        }


    }

    return res;
}

// 优先队列只比较 layer，层数小者先出队；同层不额外加入 edge ID 排序。
struct Edge {
    int id;
    int layer;
    bool operator<(const Edge& other) const {
        return layer > other.layer;
    }
};

thread_local int cid = 1;

// 按基础 truss 分桶发现三角形连通的 hull component，并纳入所需边界边。
std::unordered_map<int, component> find_component(Graph& G)
{
    std::unordered_map<int, component> res;

    vector<bool> assigned(G.m + 1, false);

    queue<int> Q;

    for (int k = 3; k < G.Truss_Table.size(); k++)
    {
        if (G.Truss_Table[k].size() == 0) continue;

        for (int i = 0; i < G.Truss_Table[k].size(); i++)
        {
            int id = G.Truss_Table[k][i];

            if (assigned[id] == false)
            {

                component comp;

                comp.resize(G.n + 1, k);

                assigned[id] = true;
                Q.push(id);

                while (Q.empty() == false)
                {
                    int eid = Q.front();
                    Q.pop();

                    int x = G.edge2[eid].first;
                    int y = G.edge2[eid].second;

                    if (Marks::visited[eid]!=Marks::visited_mark)
                    {

                        comp.add_edge(x, y, eid);

                        Marks::visited[eid]= Marks::visited_mark;
                        comp.edge3.insert(pair<int, int>(x, y));
                        comp.edge2.push_back(eid);

                    }

                      for (auto ite = G.common_neighbor[pair<int, int>(x, y)].begin(); ite != G.common_neighbor[pair<int, int>(x, y)].end(); ite++)
                            {
                             int w = *ite;
                        {

                            int eid1 = G.edge.find(pair<int, int>(x, w))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, w))->second;

                            if (G.trussness[eid1] > k && Marks::visited[eid1]!=Marks::visited_mark)
                            {

                                Marks::visited[eid1] = Marks::visited_mark;

                                comp.add_edge(x, w, eid1);
                            }

                            if (G.trussness[eid2] > k && Marks::visited[eid2] != Marks::visited_mark)
                            {

                                Marks::visited[eid2] = Marks::visited_mark;
                                comp.add_edge(y, w, eid2);
                            }

                            if (G.trussness[eid1] < k && Marks::visited[eid1] != Marks::visited_mark)
                            {

                                Marks::visited[eid1] = Marks::visited_mark;
                                comp.add_edge(x, w, eid1);
                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && Marks::visited[eid2] != Marks::visited_mark)
                            {

                                Marks::visited[eid2] = Marks::visited_mark;
                                comp.add_edge(y, w, eid2);
                                comp.edge2.push_back(eid2);
                            }

                            if (G.trussness[eid1] == k && assigned[eid1] == false)
                            {

                                Q.push(eid1);
                                assigned[eid1] = true;

                            }

                            if (G.trussness[eid2] == k && assigned[eid2] == false)
                            {

                                Q.push(eid2);

                                assigned[eid2] = true;

                            }

                        }
                    }
                }

                res[cid] = std::move(comp);

                cid++;

            }

            Marks::visited_mark++;
        }
    }

    return res;
}

// 三类初始化候选沿相同的分量编号升序遍历；仅排序编号，不改分量内容。
inline std::vector<int> sorted_component_ids(
    const std::unordered_map<int, component>& components) {
    std::vector<int> ids;
    ids.reserve(components.size());
    for (const auto& entry : components) ids.push_back(entry.first);
    std::sort(ids.begin(), ids.end());
    return ids;
}

// follower 失效后递归减少相关 support。不同层间关系走原来的分支，
// 每个三角形的更新记录在 Tri，避免重复传播。
void shrink_para(Graph& G, int discard_edge, std::unordered_set<int>* suv, int* sup, vector<pair<int, int>>& hull_pair, int K, int anchor_edge, TriangleSet* Tri)
{

    pair<int, int> edge = G.edge2[discard_edge];
    int x = edge.first;
    int y = edge.second;

    // 仅合并完全相同的扣减操作；调用位置与两侧边的处理顺序保持不变。
    auto decrease_support_and_shrink = [&](int affected_edge, int third_vertex) {
        sup[affected_edge]--;
        // insert 自身会判重，无需先执行一次相同的集合查找。
        Tri->insert(x, y, third_vertex);
        if (sup[affected_edge] < K - 1) {
            Marks::used_to_suv[affected_edge] = Marks::used_to_suv_mark;
            Marks::discard[affected_edge] = Marks::discard_mark;
            (*suv).erase(affected_edge);
            Marks::suv_membership[affected_edge] = 0;
            shrink_para(G, affected_edge, suv, sup, hull_pair, K, anchor_edge, Tri);
        }
    };

    for (int w : G.common_neighbor[edge])
    {

        {

            int e1 = G.edge[pair<int, int>(x, w)];
            int e2 = G.edge[pair<int, int>(y, w)];

            if ((*Tri).exists(x, y, w) == true) continue;

            if (!((Marks::discard[e2] == Marks::discard_mark && Marks::proccessed[e2] != Marks::proccessed_mark) || (Marks::discard[e1] == Marks::discard_mark && Marks::proccessed[e1] != Marks::proccessed_mark)))
            {

                if (hull_pair[e1].first > hull_pair[e2].first)
                {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;
                }

                if (hull_pair[e1].first == hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)
                {

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if (hull_pair[e1].second < hull_pair[e2].second)
                        {
                            if (Marks::in_suv(e1) && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)
                            {
                                decrease_support_and_shrink(e1, w);
                                if (Marks::in_suv(e2) && e2 != anchor_edge)
                                {
                                    decrease_support_and_shrink(e2, w);
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && Marks::in_suv(e2))
                            {
                                decrease_support_and_shrink(e2, w);
                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && Marks::in_suv(e1))
                            {
                                decrease_support_and_shrink(e1, w);
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second)
                        {
                            if (Marks::in_suv(e2) && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                            {
                                decrease_support_and_shrink(e2, w);
                                if (Marks::in_suv(e1) && e1 != anchor_edge)
                                {
                                    decrease_support_and_shrink(e1, w);
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && Marks::in_suv(e1))
                            {
                                decrease_support_and_shrink(e1, w);
                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && Marks::in_suv(e2))
                            {
                                decrease_support_and_shrink(e2, w);
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)
                        {
                            if (Marks::in_suv(e1) && e1 != anchor_edge)
                            {
                                decrease_support_and_shrink(e1, w);

                            }
                            if (Marks::in_suv(e2) && e2 != anchor_edge)
                            {
                                decrease_support_and_shrink(e2, w);
                                continue;

                            }

                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e1] == Marks::used_to_suv_mark)
                        {
                            if (Marks::in_suv(e2) && e2 != anchor_edge)
                            {
                                decrease_support_and_shrink(e2, w);
                                continue;

                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e2] == Marks::used_to_suv_mark)
                        {
                            if (Marks::in_suv(e1) && e1 != anchor_edge)
                            {
                                decrease_support_and_shrink(e1, w);
                                continue;

                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)
                    {

                        if (Marks::in_suv(e1) && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)
                        {
                            decrease_support_and_shrink(e1, w);

                        }

                        if (Marks::in_suv(e2) && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && (Marks::in_suv(e1) || Marks::used_to_suv[e1] == Marks::used_to_suv_mark))
                        {
                            if (Marks::in_suv(e2) && e2 != anchor_edge)
                            {
                                decrease_support_and_shrink(e2, w);
                                continue;
                            }
                        }

                        if (!Marks::in_suv(e2) && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::in_suv(e1))
                        {
                            decrease_support_and_shrink(e1, w);
                        }

                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second && hull_pair[e1].second > hull_pair[discard_edge].second)
                    {

                        if (Marks::in_suv(e2) && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                        {
                            decrease_support_and_shrink(e2, w);

                        }

                        if (Marks::in_suv(e1) && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && (Marks::in_suv(e2) || Marks::used_to_suv[e2] == Marks::used_to_suv_mark))
                        {
                            if (Marks::in_suv(e1))
                            {
                                decrease_support_and_shrink(e1, w);
                                continue;
                            }
                        }

                        if (!Marks::in_suv(e1) && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::in_suv(e2))
                        {
                            decrease_support_and_shrink(e2, w);
                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)
                    {
                        if (Marks::in_suv(e1))
                        {
                            decrease_support_and_shrink(e1, w);

                        }
                        if (Marks::in_suv(e2))
                        {
                            decrease_support_and_shrink(e2, w);
                            continue;

                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)
                    {
                        if ((Marks::used_to_suv)[e1] == Marks::used_to_suv_mark && Marks::in_suv(e2))
                        {
                            decrease_support_and_shrink(e2, w);
                        }
                        if ((Marks::used_to_suv)[e2] == Marks::used_to_suv_mark && Marks::in_suv(e1))
                        {
                            decrease_support_and_shrink(e1, w);
                        }
                    }

                }

                if (hull_pair[e1].first < hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if (Marks::in_suv(e1) && e1 != anchor_edge)
                        {
                            decrease_support_and_shrink(e1, w);

                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second)
                    {
                        if (Marks::in_suv(e1) && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && e1 != anchor_edge)
                        {
                            decrease_support_and_shrink(e1, w);

                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first)
                {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if (Marks::in_suv(e2) && e2 != anchor_edge)
                        {
                            decrease_support_and_shrink(e2, w);

                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if (Marks::in_suv(e2) && e2 != anchor_edge)
                        {
                            decrease_support_and_shrink(e2, w);

                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first)
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if (Marks::in_suv(e1) && e1 != anchor_edge)
                        {
                            decrease_support_and_shrink(e1, w);

                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if (Marks::in_suv(e1) && e1 != anchor_edge)
                        {
                            decrease_support_and_shrink(e1, w);

                        }
                    }
                }
            }

        }

    }

    Marks::proccessed[discard_edge] = Marks::proccessed_mark;

}

// 估算候选边还能得到的支持：内层未丢弃边与当前生存边都可提供支持。
inline int get_support_upper_bound_para(Graph& G, int eid, vector<pair<int, int>>& hull_pair, component& comp)
{

    pair<int, int> edge = G.edge2[eid];

    int trussness_eid = hull_pair[eid].first;
    int layer_eid = hull_pair[eid].second;

    int x = edge.first;
    int y = edge.second;

    int sup_upper = 0;

    for (int w : G.common_neighbor[edge])
    {

        {

            int eid1 = comp.edge[pair<int, int>(x, w)];

            int eid2 = comp.edge[pair<int, int>(y, w)];

            bool inner_1 = false;
            bool suv_1 = false;
            int trussness_eid1 = hull_pair[eid1].first;

            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;

            int layer_eid2 = hull_pair[eid2].second;

            if ((trussness_eid1 > trussness_eid) || (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) && Marks::discard[eid1] != Marks::discard_mark)) inner_1 = true;
            if (Marks::in_suv(eid1)) suv_1 = true;

            if ((trussness_eid2 > trussness_eid) || (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) && Marks::discard[eid2] != Marks::discard_mark)) inner_2 = true;
            if (Marks::in_suv(eid2)) suv_2 = true;

            if ((inner_1 || suv_1) && (inner_2 || suv_2))
            {
                sup_upper++;
            }

        }
    }

    return sup_upper;
}

// 固定单条 anchor，按层队列扫描潜在 follower；支持不足时调用 shrink_para。
// 搜索层次直接读取 hull_pair，不另行维护未消费的最大层数。
inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_para(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, component& comp)
{

    TriangleSet Tri;

    std::unordered_map<int, vector<int>> res;

    map<int, priority_queue<Edge>> classified_edges;

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int w : comp.neighbors(x))
    {
        if (comp.edge.find(pair<int, int>(y, w)) != comp.edge.end())

        {
            int e_1 = comp.edge[pair<int, int>(x, w)];
            int e_2 = comp.edge[pair<int, int>(y, w)];

            if (hull_pair[e_1].first > hull_pair[e_2].first)
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;
            }

            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)
                {

                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    classified_edges[hull_pair[anchor_edge].first].push(e1);
                    classified_edges[hull_pair[anchor_edge].first].push(e2);

                }
            }

            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    classified_edges[hull_pair[anchor_edge].first].push(e1);
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    classified_edges[hull_pair[e_1].first].push(e1);

                    classified_edges[hull_pair[e_2].first].push(e2);

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    classified_edges[hull_pair[e_1].first].push(e1);
                }
            }

        }
    }

    // 集合仍按原方式插入、删除和遍历；密集边编号的成员查询改用标记数组。
    std::unordered_set<int> suv;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)
    {
        int K = iter->first;
        if (K != comp.k) continue;

        Marks::visited[anchor_edge] = Marks::visited_mark;
        suv.insert(anchor_edge);
        Marks::suv_membership[anchor_edge] = Marks::visited_mark;

        // 保留各分支原来的调用顺序；Edge 仍只按 layer 比较，不新增 ID 并列规则。
        const auto schedule_if_unseen = [&](const Edge& next) {
            if (Marks::visited[next.id] != Marks::visited_mark &&
                Marks::ifexist[next.id] != Marks::ifexist_mark) {
                Marks::ifexist[next.id] = Marks::ifexist_mark;
                classified_edges[K].push(next);
            }
        };
        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();

            int sup = get_support_upper_bound_para(G, e, hull_pair, comp);

            if (sup >= K - 1)
            {

                if (Marks::visited[e] != Marks::visited_mark)
                {
                    suv.insert(e);
                    Marks::suv_membership[e] = Marks::visited_mark;

                    Marks::s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    for (int w : G.common_neighbor[{u, v}])
                    {
                        {
                            int e_1 = comp.edge[pair<int, int>(u, w)];
                            int e_2 = comp.edge[pair<int, int>(v, w)];

                            if (hull_pair[e_1].first > hull_pair[e_2].first)
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)
                                {
                                    schedule_if_unseen(e1);

                                    schedule_if_unseen(e2);
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    schedule_if_unseen(e2);

                                    schedule_if_unseen(e1);

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && Marks::discard[e_2] != Marks::discard_mark)
                                {
                                    schedule_if_unseen(e1);
                                    schedule_if_unseen(e2);

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    schedule_if_unseen(e1);

                                    schedule_if_unseen(e2);

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)
                                {
                                    schedule_if_unseen(e1);

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)
                                {
                                    schedule_if_unseen(e1);

                                }
                            }

                        }

                    }

                    Marks::visited[e] = Marks::visited_mark;

                }

            }

            else
            {

                Marks::discard[e] = Marks::discard_mark;
                Marks::s[e] = -1;

                shrink_para(G, e, &suv, Marks::s.data(), hull_pair, K, anchor_edge, &Tri);

                Tri.clear();

                Marks::proccessed_mark++;
                Marks::used_to_suv_mark++;

            }

        }

        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[K].push_back(*it);

        }

        suv.clear(); // 下方推进 visited_mark，同时使本轮成员标记失效。

        Marks::discard_mark++;

        Marks::visited_mark++;

    }

    Marks::ifexist_mark++;

    return res;
}

#endif
