#pragma once
//
// Created by 裘鸿波 on 2023/3/20.
//

#define _CRT_SECURE_NO_WARNINGS
#include "Graph.h"
#include "Component.h"
#include <random>
#include<algorithm>
#include <chrono>

#ifndef TEST_ALGORITHMS_H
#define TEST_ALGORITHMS_H
#include<iostream>
#include <chrono>
#include <string>
#include <fstream>
#include <vector>
#include <map>
#include <unordered_set>
#include <unordered_map>
#include <set>
#include<omp.h>
#include <future>
#define INF 1000000
#include <sys/mman.h>
#include <unistd.h>
#include <cstddef>
#include <cstdint>
#include <memory_resource>

using namespace std;

std::vector<std::vector<int>> enumerateCombinations(std::vector<int>& nums, int b) {
    std::vector<std::vector<int>> result;
    std::vector<int> currentCombo;

    // 辅助函数，用于生成组合
    std::function<void(int, int)> generateCombinations = [&](int index, int remaining) {
        if (remaining == 0) {
            result.push_back(currentCombo);
            return;
        }

        for (int i = index; i < nums.size(); ++i) {
            currentCombo.push_back(nums[i]);
            generateCombinations(i + 1, remaining - 1);
            currentCombo.pop_back();
        }
    };

    generateCombinations(0, b);
    return result;
}


thread_local std::vector<long int> Marks::ifexist;
thread_local std::vector<long int> Marks::suv;
thread_local std::vector<long int> Marks::discard;
thread_local std::vector<long int> Marks::visited;
thread_local std::vector<long int> Marks::used_to_suv;
thread_local std::vector<long int> Marks::proccessed;
thread_local int* Marks::s;


thread_local long int Marks::ifexist_mark = 1;
thread_local long int Marks::suv_mark = 1;
thread_local long int Marks::discard_mark = 1;
thread_local long int Marks::visited_mark = 1;
thread_local long int Marks::used_to_suv_mark = 1;
thread_local long int Marks::proccessed_mark = 1;

thread_local queue<pair<int, int>> Q;

//inline std::pmr::monotonic_buffer_resource GLOBAL_POOL(10ull * 1024 * 1024 * 1024);

//vector<std::pmr::unordered_set<int>*> GLOBAL_NEIGHBOR;

long long coun = 0;

long long shrink_time = 0;

long long mmap_time = 0;

long long nummap_time = 0;

long long support_time = 0;

long long BFS_time = 0;

long long reuse_time = 0;

long long hullpair_time = 0;

long long followers_time = 0;

long long Tri_clear_time = 0;

long long suv_clear_time = 0;

long long tri_time = 0;

long long tri_search_time = 0;

long long para_time = 0;

long long comm_time = 0;

long long min_truss_time = 0;

long long neig_init_time = 0;

long long edgecollect_time = 0;

long long ptr_delete_time=0;

long long search_time = 0;

long long vis_time = 0;

long long erase_time = 0;

long long insert_time = 0;

struct TreeNode
{
    int id;        //树的id
    int K;         //树节点内边的trusssness值
    int P;         //树的父节点
    vector<int> C;         //树的叶子节点
    vector<int> E; //树包含的边
    vector<pair<int, int>> edges;  //存储具体的边
};



vector<pair<int, int>> get_hull_pair(Graph& G, int(*max));    //返回图中所有边的hull_pair

vector<pair<int, int>> c;

vector<int> compute_anchor_followers(Graph& G, vector<int> anchoreid, vector<int> &trussness)  //计算anchorset的所有followers.
{
    vector<int> res;
    for (int i = 0; i < trussness.size(); i++)
    {
        if (trussness[i] != G.trussness[i] && std::find(anchoreid.begin(), anchoreid.end(), i) == anchoreid.end())
        {
            for (int j = 0; j < trussness[i] - G.trussness[i]; j++)  //若有边trussness为提升为2以上，则存对应的个数
            {
                res.push_back(i);
                // cout << "follower " << i << "trussness " << G.trussness[i] << endl;

            }

        }
    }
    return res;
}

vector<int> greedy_anchor(Graph& G, int b) //base算法，贪心框架
{
    
    auto start_SLA = std::chrono::high_resolution_clock::now();
    int sum_trussness = 0;
    vector<int> anchorset;
    auto t = 0;
   // anchorset.push_back(2090);
    //anchorset.push_back(19240);

    while (anchorset.size() < b)  //每次选择一条提升最大的边
    {
        
        int eid = -1;
        int max = 0;
        vector<int> trussnessbuffer;  //暂存所有边anchore后的trussness
        trussnessbuffer = G.computetruss(anchorset);//重新计算anchored一条边后的 trussness
        vector<int> followers_before;
        followers_before = compute_anchor_followers(G, anchorset, trussnessbuffer);


        for (int i = 0; i <G.m; i++)   //计算以每一条边作为anchoredset所带来的提升
        {
            //if(i%5000==0)
            //cout << i << endl;
            
            if (std::find(anchorset.begin(), anchorset.end(), i) == anchorset.end())
            {
                vector<int> anchor_buffer(anchorset);
                vector<int> followers_after;
                anchor_buffer.push_back(i);
                vector<int> trussness_after;
                trussness_after = G.computetruss(anchor_buffer);
                followers_after = compute_anchor_followers(G, anchor_buffer, trussness_after);


                if (followers_after.size() > followers_before.size() && followers_after.size() - followers_before.size() > max)
                {
                    max = followers_after.size() - followers_before.size();
                    //cout<<"fuck"<<i<<endl;
                    eid = i;
                   
                }

            }
            
           
        }


       
        //t = t + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();
        auto end_SLA = std::chrono::high_resolution_clock::now();
        cout << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;
        cout << anchorset.size() << endl;
        cout<<eid<<endl;
        cout <<"max" << max << endl;
        anchorset.push_back(eid);
    }

    return anchorset;
}

int generateRandomNumber(int max) {
    // 创建一个随机数生成器引擎
    std::random_device rd; // 使用硬件熵源生成种子
    std::mt19937 gen(rd()); // Mersenne Twister 伪随机数生成器引擎
    std::uniform_int_distribution<int> distribution(0, max); // 定义均匀分布，范围是[0, max]

    // 生成随机数
    int randomNum = distribution(gen);
    return randomNum;
}

Graph getsubGraph(Graph &G)
{
    Graph res;

    //随机选择一个节点
    int nodeid=generateRandomNumber(G.n+1);

    vector<int> node;
    vector<pair<int, int>> edge;
    queue<int> Q;

    Q.push(nodeid);

    while (node.size() < 25)
    {
        int n = Q.front();
        Q.pop();
        node.push_back(n);



        for (int i = 0; i < G.neighbor[n].size(); i++)
        {
            Q.push(G.neighbor[n][i]);
        }
    }



    for(int i = 0; i < node.size(); i++)  //找这些点之间的边
    {
        for(int j = 0; j < node.size(); j++)
        {
            if (i == j) continue;

            if (G.edge.find(pair<int, int>(node[i], node[j])) != G.edge.end())
            {
                edge.push_back(pair<int, int>(node[i], node[j]));
            }
        }
    }

    res.Init_Graph(edge);

    return res;
}

void writeSubGraphsToFile(const std::vector<std::pair<int, int>>& data, const std::string& filename) {
    std::ofstream outFile(filename);

    if (!outFile) {
        std::cerr << "Error opening file: " << filename << std::endl;
        return;
    }

    for (const auto& pair : data) {
        outFile << pair.first << " " << pair.second << std::endl;
    }

    outFile.close();
}

vector<int> exact(Graph &G,int b)
{
    auto s = std::chrono::high_resolution_clock::now();
    //vector<int> followers;
    vector<int> edgeid(G.m);
    
    for (int i = 0; i < G.m; i++)
        edgeid[i] = i;

    vector<std::vector<int>> combined = enumerateCombinations(edgeid,b);

    vector<int> trussnessbuffer;  //暂存所有边anchore后的trussness
    //trussnessbuffer = G.computetruss(anchorset);//重新计算anchored一条边后的 trussness
    vector<int> followers;
    
    int max = 0;
    long long sel = -1;
    for ( long long i=0;i<combined.size();i++)
    {
        
        trussnessbuffer = G.computetruss(combined[i]);
        followers = compute_anchor_followers(G, combined[i], trussnessbuffer);
        if (followers.size()>max)
        {
            max = followers.size();
            sel = i;
        }
        
    }
    cout << "trussness gain=" << max << endl;
    cout << "b" << b << endl;
    auto e = std::chrono::high_resolution_clock::now();
    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;
    return combined[sel];
}

int Radom(Graph& G, int b)  //随机选择b条边作为anchor边  利用一次trussdecomposition计算trussness gain  返回trussness gain
{
    //Graph g = G;
    vector<int> anchor_set;
    std::random_device rd;
    std::mt19937 gen(rd()); // 使用 Mersenne Twister 引擎

    // 定义一个整数分布，范围是边的id
    std::uniform_int_distribution<> dis(0, G.m);

    // 生成随机数


    while (b > 0)  //随机选择b个anchor边
    {
        int random_number = dis(gen);
        anchor_set.push_back(random_number);
        b--;
    }

    vector<int> tru = G.computetruss(anchor_set);//计算 anchor随机边后的  trussness

    int res= compute_anchor_followers(G, anchor_set, tru).size();
    return res;

}

struct supportstruct
{
    int eid;
    int support;

    bool operator<(const supportstruct& other) const {
        return support > other.support;
    }

};

std::vector<int> getRandomNonRepeatingIndicesFromTop20Percent(const std::vector<int>& data, int b) {
    if (data.empty()) {
        std::cerr << "Vector is empty." << std::endl;
        return {}; // 返回一个空向量或抛出异常
    }

    // 计算需要选择的元素数量
    int numElementsToSelect = static_cast<int>(0.2 * data.size());

    if (numElementsToSelect == 0) {
        std::cerr << "Vector is too small to select from the top 20%." << std::endl;
        return {}; // 返回一个空向量或抛出异常
    }

    // 复制数据，以便不修改原始向量
    std::vector<int> sortedData = data;

    // 使用部分排序找到前20%最大的元素
    std::partial_sort(sortedData.begin(), sortedData.begin() + numElementsToSelect, sortedData.end(), std::greater<int>());

    // 初始化随机数生成器
    std::random_device rd;
    std::mt19937 gen(rd());

    // 随机选择b个不重复元素的下标
    std::vector<int> selectedIndices;
    std::set<int> selectedIndicesSet;
    while (selectedIndices.size() < b) {
        std::uniform_int_distribution<int> dist(0, numElementsToSelect - 1);
        int randomIndex = dist(gen);

        // 确保不重复选择相同的元素
        if (selectedIndicesSet.insert(randomIndex).second) {
            selectedIndices.push_back(randomIndex);
        }
    }

    return selectedIndices;
}

int max_support(Graph &G, int b)//选取支持度最大的b条边进行anchor
{
    vector<int> anchor_set=getRandomNonRepeatingIndicesFromTop20Percent(G.sup,b);

    vector<int> tru = G.computetruss(anchor_set);
    int res=compute_anchor_followers(G, anchor_set, tru).size();

    return res ;
}




int a = 0;

int maximal_route_size = 0;

int minmal_route_size = INF;

int sum_size = 0;

int fuck = 0;

inline vector<int> findCommonNeighbors(const std::vector<std::unordered_set<int>*>& neighbor, int node1, int node2) {
    vector<int> commonNeighbors;

    // 检查节点1和节点2是否有效
    if (node1 >= 0 && node1 < neighbor.size() && node2 >= 0 && node2 < neighbor.size()) {
        const std::unordered_set<int>* neighbors1 = neighbor[node1];
        const std::unordered_set<int>* neighbors2 = neighbor[node2];

        // 找到两个节点的公共邻居
        for (int neighbor : *neighbors1) {
            if ((*neighbors2).find(neighbor) != (*neighbors2).end()) {
                commonNeighbors.push_back(neighbor);
            }
        }
    }

    return commonNeighbors;
}   //找哈希表中两个点的公告邻居

inline vector<int> findCommonNeighbors(unordered_set<int>** neighbor, int node1, int node2) {
    vector<int> commonNeighbors;

    // 假设访问的 node1/node2 都合法，检查 nullptr
    unordered_set<int>* neighbors1 = neighbor[node1];
    unordered_set<int>* neighbors2 = neighbor[node2];

    if (neighbors1 && neighbors2) {
        // 遍历较小集合，提高效率
        if (neighbors1->size() > neighbors2->size()) swap(neighbors1, neighbors2);

        for (int v : *neighbors1) {
            if (neighbors2->find(v) != neighbors2->end()) {
                commonNeighbors.push_back(v);
            }
        }
    }

    return commonNeighbors;
}

inline vector<int> findCommonNeighbors(const std::vector<std::unordered_set<int>>& neighbor, int node1, int node2) {
    vector<int> commonNeighbors;

    // 检查节点1和节点2是否有效
    if (node1 >= 0 && node1 < neighbor.size() && node2 >= 0 && node2 < neighbor.size()) {
        const std::unordered_set<int> neighbors1 = neighbor[node1];
        const std::unordered_set<int> neighbors2 = neighbor[node2];

        // 找到两个节点的公共邻居
        for (int neighbor : neighbors1) {
            if ((neighbors2).find(neighbor) != (neighbors2).end()) {
                commonNeighbors.push_back(neighbor);
            }
        }
    }

    return commonNeighbors;
}   //找哈希表中两个点的公告邻居  // 重载

void tree(Graph& G, vector<pair<int, int>>& edge, int rootid, std::unordered_map<int, TreeNode>* Tree) //计算三角形联通的子图
{
    //cout << a << endl;
    //a++;
    //vector<TreeNode> res;
    if (edge.size() == 0)//若图为空，则直接返回空树
    {
        return;
    }

    //p = ((*Tree).back());
    //auto aaaa = std::chrono::high_resolution_clock::now();
    //vector<int> del;
    int K_min = G.trussness[G.edge.find(edge[0])->second];  //初始化最小值
    for (int i = 0; i < edge.size(); i++)  //计算trussness的最小值
    {
        //int eid = G.edge.find(edge[i])->second;
        int trussness = G.trussness[G.edge.find(edge[i])->second];


        if (trussness < K_min)
        {
            K_min = G.trussness[G.edge.find(edge[i])->second];
        }

    }
    if (K_min == INF)  //anchor edge不加入任何树节点
    {
        return;
    }



    vector<std::unordered_set<int>*>  neighbor(G.n + 1);


    for (int i = 0; i < edge.size(); i++)
    {
        if (neighbor[edge[i].first] == nullptr)  //若指针指向空，则表示该处邻居节点没有初始化，则初始化后再添加
        {
            neighbor[edge[i].first] = new std::unordered_set<int>();
            neighbor[edge[i].first]->insert(edge[i].second);
        }
        else
        {
            neighbor[edge[i].first]->insert(edge[i].second);
        }

        if (neighbor[edge[i].second] == nullptr)  //同理
        {
            neighbor[edge[i].second] = new std::unordered_set<int>();
            neighbor[edge[i].second]->insert(edge[i].first);
        }
        else
        {
            neighbor[edge[i].second]->insert(edge[i].first);
        }
    }



    vector<int> visited(G.m + 1);
    queue<pair<int, int>> Q;   //广度优先遍历队列
    for (int i = 0; i < edge.size(); i++)  //对子图进行广度优先搜索
    {


        int eid = G.edge.find(edge[i])->second;
        if (visited[eid] == 0)//若这条边未访问过   则从该边开始是个新的三角形联通的子图
        {
            TreeNode node;
            node.K = K_min;
            neighbor[edge[i].first]->erase(edge[i].second);   //访问过就删除邻居信息，避免大量的无效搜索
            neighbor[edge[i].second]->erase(edge[i].first);
            if (rootid == -1)
            {
                node.P = -1;
            }
            else
            {
                node.P = rootid;
            }


            int id = -1;
            vector<pair<int, int>> edge_next_iteration;   //存储下一轮递归的边
            visited[eid] = 1;  //设置成已访问
            if (G.trussness[eid] == K_min)
            {
                node.E.push_back(eid);
                node.edges.push_back(edge[i]);
                if (id == -1)
                {
                    id = eid;
                }
            }
            else
            {
                edge_next_iteration.push_back(edge[i]);
            }


            Q.push(edge[i]);  //入队，从该元素进行访问
            while (Q.size() != 0)
            {
                pair<int, int> e = Q.front();
                Q.pop();

                int x = e.first;
                int y = e.second;


                neighbor[y]->erase(x);   //访问过就删除邻居信息，避免大量的无效搜索
                neighbor[x]->erase(y);


                vector<int> commonneighbor = findCommonNeighbors(neighbor, x, y);


                for (int j = 0; j < commonneighbor.size(); j++)  //逐个处理三角形
                {
                    int w = commonneighbor[j];
                    int e_1 = G.edge[pair<int, int>(x, w)];
                    int e_2 = G.edge[pair<int, int>(y, w)];
                    if (visited[e_1] == 0)//若该边未被访问
                    {

                        Q.push(pair<int, int>(x, w));
                        if (G.trussness[e_1] == K_min)
                        {
                            node.E.push_back(e_1);
                            node.edges.push_back(pair<int, int>(x, w));
                            if (id == -1)
                            {
                                id = e_1;
                            }
                            if (e_1 < id)
                            {
                                id = e_1;
                            }
                        }
                        else
                        {
                            //cout << x << " " << w << endl;
                            edge_next_iteration.push_back(pair<int, int>(x, w));
                        }


                        visited[e_1] = 1;  //设置成已访问
                    }

                    if (visited[e_2] == 0)//若该边未被访问
                    {
                        Q.push(pair<int, int>(y, w));
                        if (G.trussness[e_2] == K_min)
                        {
                            node.E.push_back(e_2);
                            node.edges.push_back(pair<int, int>(y, w));
                            if (id == -1)  //id=-1表示没有被赋值过
                            {
                                id = e_2;
                            }
                            if (e_2 < id)
                            {
                                id = e_2;

                            }
                        }
                        else
                        {
                            //cout << x << " " << w << endl;
                            edge_next_iteration.push_back(pair<int, int>(y, w));
                        }


                        visited[e_2] = 1;  //设置成已访问
                    }
                }

            }     //广度搜索完一轮

            //针对这个三角形联通的component进行下一轮递归
            if (node.edges.size() > 0)
            {
                node.id = id;
                if (rootid != -1)  (*Tree).find(rootid)->second.C.push_back(node.id);  //该节点不是根节点
                (*Tree).insert(make_pair(node.id, node));
                if (edge_next_iteration.size() > 0)
                    tree(G, edge_next_iteration, node.id, Tree);
            }
            else
            {
                if (edge_next_iteration.size() > 0)
                    tree(G, edge_next_iteration, rootid, Tree);
            }
        }
    }


    //释放内存
    for (int i = 0; i < neighbor.size(); ++i) {
        delete neighbor[i];
    }
    //return res;
}

void tree_update(Graph& G, vector<pair<int, int>>& edge, int rootid, std::unordered_map<int, TreeNode>* Tree) //计算三角形联通的子图
{
    //cout << a << endl;
    //a++;
    //vector<TreeNode> res;
    if (edge.size() == 0)//若图为空，则直接返回空树
    {
        return;
    }

    //p = ((*Tree).back());
    //auto start1 = std::chrono::high_resolution_clock::now();
    //vector<int> del;
    int K_min = G.trussness[G.edge.find(edge[0])->second];  //初始化最小值
    for (int i = 0; i < edge.size(); i++)  //计算trussness的最小值
    {
        //int eid = G.edge.find(edge[i])->second;
        int trussness = G.trussness[G.edge.find(edge[i])->second];


        if (trussness< K_min)
        {
            K_min = G.trussness[G.edge.find(edge[i])->second];
        }
       
    }

    if (K_min == INF)  //anchor edge不加入任何树节点
    {
        return;
    }
    //auto end1 = std::chrono::high_resolution_clock::now();
    //min_truss_time = min_truss_time + std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
    
   // auto start2 = std::chrono::high_resolution_clock::now();
    //vector<std::unordered_set<int>*>  neighbor(G.n + 1,nullptr);
    //vector<std::unordered_set<int>*> neighbor(G.n + 1, nullptr);
    //auto start2 = std::chrono::high_resolution_clock::now();
    auto neighbor = (std::unordered_set<int>**) mmap(
        nullptr,
        (G.n + 1) * sizeof(std::unordered_set<int>*),
        PROT_READ | PROT_WRITE,
        MAP_ANONYMOUS | MAP_PRIVATE,
        -1,
        0
    );

 

    //// 初始化为 nullptr
   
    //for (int i = 0; i <= G.n; ++i) neighbor[i] = nullptr;

    for (int i = 0; i < edge.size(); i++)
    {
        if (neighbor[edge[i].first] == nullptr)  //若指针指向空，则表示该处邻居节点没有初始化，则初始化后再添加
        {
            neighbor[edge[i].first] = new std::unordered_set<int>();
            //neighbor[edge[i].first]= new (&GLOBAL_POOL) std::pmr::unordered_set<int>(&GLOBAL_POOL);
            neighbor[edge[i].first]->insert(edge[i].second);
        }
        else
        {
            neighbor[edge[i].first]->insert(edge[i].second);
        }

        if (neighbor[edge[i].second] == nullptr)  //同理
        {
            neighbor[edge[i].second] = new std::unordered_set<int>();
            //neighbor[edge[i].second] = new (&GLOBAL_POOL) std::pmr::unordered_set<int>(&GLOBAL_POOL);
            neighbor[edge[i].second]->insert(edge[i].first);
        }
        else
        {
            neighbor[edge[i].second]->insert(edge[i].first);
        }
    }
    //auto end2 = std::chrono::high_resolution_clock::now();
    //neig_init_time = neig_init_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    //auto start6 = std::chrono::high_resolution_clock::now();
    //vector<int> visited(G.m + 1);
    bool* visited = (bool*)mmap(nullptr, (G.m + 1) * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //queue<pair<int, int>> Q;   //广度优先遍历队列
    //auto end6 = std::chrono::high_resolution_clock::now();
    //vis_time = vis_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();


    
    for (int i = 0; i < edge.size(); i++)  //对子图进行广度优先搜索
    //for(int i = 0; i < G.m; i++)
    {

        //int eid = i;
        
        int eid = G.edge.find(edge[i])->second;
        if (G.trussness[eid] == 2)
        {
			visited[eid] = true;
            continue;
        }
        //if (Marks::visited[eid] != Marks::visited_mark)//若这条边未访问过   则从该边开始是个新的三角形联通的子图
        if(visited[eid]== false)
        {
            //auto start5 = std::chrono::high_resolution_clock::now();
            TreeNode node;
            node.K = K_min;
            //auto start7 = std::chrono::high_resolution_clock::now();
            neighbor[edge[i].first]->erase(edge[i].second);   //访问过就删除邻居信息，避免大量的无效搜索
            neighbor[edge[i].second]->erase(edge[i].first);

            //auto end7 = std::chrono::high_resolution_clock::now();
            //erase_time = erase_time + std::chrono::duration_cast<std::chrono::microseconds>(end7 - start7).count();

            if (rootid == -1)
            {
                node.P = -1;
            }
            else
            {
                node.P = rootid;
            }


            int id = -1;
            vector<pair<int, int>> edge_next_iteration;   //存储下一轮递归的边
            visited[eid] = true;  //设置成已访问
            //Marks::visited[eid] = Marks::visited_mark;
            if (G.trussness[eid] == K_min)
            {
                node.E.push_back(eid);
                node.edges.push_back(edge[i]);
                if (id == -1)
                {
                    id = eid;
                }
            }
            else
            {
                edge_next_iteration.push_back(edge[i]);
            }


            Q.push(edge[i]);  //入队，从该元素进行访问
            //auto start3 = std::chrono::high_resolution_clock::now();
            while (Q.size() != 0)
            {
                pair<int, int> e = Q.front();
                Q.pop();

                int x = e.first;
                int y = e.second;


                neighbor[y]->erase(x);   //访问过就删除邻居信息，避免大量的无效搜索
                neighbor[x]->erase(y);

                //auto start= std::chrono::high_resolution_clock::now();
                vector<int> commonneighbor = findCommonNeighbors(neighbor, x, y);
               // auto end = std::chrono::high_resolution_clock::now();
                //comm_time = comm_time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();

                for (int j = 0; j < commonneighbor.size(); j++)  //逐个处理三角形
                {
                    int w = commonneighbor[j];
                    int e_1 = G.edge[pair<int, int>(x, w)];
                    int e_2 = G.edge[pair<int, int>(y, w)];
                    if (visited[e_1] == false)//若该边未被访问
                    //if (Marks::visited[e_1]!=Marks::visited_mark)
                    {

                        Q.push(pair<int, int>(x, w));
                        if (G.trussness[e_1] == K_min)
                        {
                            node.E.push_back(e_1);
                            node.edges.push_back(pair<int, int>(x, w));
                            if (id == -1)
                            {
                                id = e_1;
                            }
                            if (e_1 < id)
                            {
                                id = e_1;
                            }
                        }
                        else
                        {
                            //cout << x << " " << w << endl;
                            edge_next_iteration.push_back(pair<int, int>(x, w));
                        }


                        visited[e_1] = true;  //设置成已访问
                        //Marks::visited[e_1] = Marks::visited_mark;
                    }

                    if (visited[e_2] == false)//若该边未被访问
                    //if (Marks::visited[e_2] != Marks::visited_mark)//若该边未被访问
                    {
                        Q.push(pair<int, int>(y, w));
                        if (G.trussness[e_2] == K_min)
                        {
                            node.E.push_back(e_2);
                            node.edges.push_back(pair<int, int>(y, w));
                            if (id == -1)  //id=-1表示没有被赋值过
                            {
                                id = e_2;
                            }
                            if (e_2 < id)
                            {
                                id = e_2;

                            }
                        }
                        else
                        {
                            //cout << x << " " << w << endl;
                            edge_next_iteration.push_back(pair<int, int>(y, w));
                        }


                        visited[e_2] = true;  //设置成已访问
                        //Marks::visited[e_2] = Marks::visited_mark;
                    }
                }
              
            }     //广度搜索完一轮
            
           
            //auto end3 = std::chrono::high_resolution_clock::now();
            //edgecollect_time = edgecollect_time + std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count();
            //针对这个三角形联通的component进行下一轮递归

            //auto end5 = std::chrono::high_resolution_clock::now();
            //search_time = search_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();
            if (node.edges.size() > 0)
            {
                node.id = id;
                if (rootid != -1)  (*Tree).find(rootid)->second.C.push_back(node.id);  //该节点不是根节点
                //auto start8 = std::chrono::high_resolution_clock::now();
                (*Tree).insert(make_pair(node.id, node));
                //auto end8 = std::chrono::high_resolution_clock::now();
                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end8 - start8).count();

                if (edge_next_iteration.size() > 0)
                    tree_update(G, edge_next_iteration, node.id, Tree);
            }
            else
            {
                if (edge_next_iteration.size() > 0)
                    tree_update(G, edge_next_iteration, rootid, Tree);
            }
            
        }

        //
    }
   


    //auto start4 = std::chrono::high_resolution_clock::now();
    //释放内存
    munmap(visited, (G.m+1) * sizeof(bool));
    /*for (int i = 0; i < neighbor.size(); ++i) {
        if(neighbor[i]!=nullptr)
        delete neighbor[i];
    }*/
    //for (int i = 0; i <= G.n; ++i) {
    //    if (neighbor[i]) {
    //        neighbor[i]->clear();   // 清空 unordered_set 内的所有元素
    //        // neighbor[i] = nullptr; // 如果想完全重置指针，可以加上这一行
    //    }
    //}
    munmap(neighbor, (G.n + 1) * sizeof(unordered_set<int>*));
    //auto end4 = std::chrono::high_resolution_clock::now();
    //ptr_delete_time = ptr_delete_time + std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();
    //return res;
}

vector<vector<pair<int, int>>> Triangle_Connected_Component(Graph& G, vector<pair<int, int>>& edge) //计算三角形联通的子图
{
    vector<vector<pair<int, int>>> TCCP;

    vector<int>* neighbor;
    neighbor = new vector<int>[G.n + 1];
    for (int i = 0; i < edge.size(); i++)    //初始化neighbor
    {
        if (std::find(neighbor[edge[i].first].begin(), neighbor[edge[i].first].end(), edge[i].second) == neighbor[edge[i].first].end())
        {
            neighbor[edge[i].first].push_back(edge[i].second);
        }
        if (std::find(neighbor[edge[i].second].begin(), neighbor[edge[i].second].end(), edge[i].first) == neighbor[edge[i].second].end())
        {
            neighbor[edge[i].second].push_back(edge[i].first);
        }
    }
   

    vector<int> visited(G.m + 1);
    queue<pair<int, int>> Q;   //广度优先遍历队列
    for (int i = 0; i < edge.size(); i++)
    {
        int eid = G.edge.find(edge[i])->second;
        if (visited[eid] == 0)//若这条边未访问过   则从该边开始是个新的三角形联通的子图
        {
            vector<pair<int, int>> buffer;
            buffer.push_back(edge[i]);
            visited[eid] = 1;  //设置成已访问
            Q.push(edge[i]);  //入队，从该元素进行访问
            while (Q.size() != 0)
            {
                //cout << "121" << endl;
                pair<int, int> e = Q.front();
                Q.pop();

                //cout << "111" << endl;
                //buffer.push_back(e);//存储一个三角形相连的子图结果
                int x = e.first;
                int y = e.second;
                //cout << x << "  " << y << endl;
                for (int j = 0; j < neighbor[x].size(); j++)
                {
                    int w = neighbor[x][j];
                    int e_1 = G.edge[pair<int, int>(x, w)];
                    if (std::find(neighbor[y].begin(), neighbor[y].end(), neighbor[x][j]) != neighbor[y].end())  //找到一个三角形
                    {
                        int e_2 = G.edge[pair<int, int>(y, w)];
                        //cout << neighbor[x][j] << endl;
                        if (visited[e_1] == 0)//若该边未被访问
                        {

                            Q.push(pair<int, int>(x, neighbor[x][j]));
                            buffer.push_back(pair<int, int>(x, neighbor[x][j]));
                            visited[e_1] = 1;  //设置成已访问
                        }
                        if (visited[e_2] == 0)//若该边未被访问
                        {
                            Q.push(pair<int, int>(y, neighbor[x][j]));
                            buffer.push_back(pair<int, int>(y, neighbor[x][j]));
                            visited[e_2] = 1;  //设置成已访问
                        }
                    }
                }

            }
            //if(buffer.size()>100)
            //cout << buffer.size() << endl;
            TCCP.push_back(buffer);
        }
    }
    delete[] neighbor;
    return TCCP;
}

void WriteTreeToFile(const std::vector<TreeNode>& tree, const std::string& filename)    //将树写入文件  
{
    std::ofstream file(filename);

    if (!file.is_open())
    {
        std::cerr << "Error: Failed to open file for writing." << std::endl;
        return;
    }

    for (const TreeNode& node : tree)
    {
        file << "id: " << node.id << std::endl;
        file << "K: " << node.K << std::endl;
        file << "P: " << node.P << std::endl;

        file << "C: ";
        for (int c : node.C)
        {
            file << c << " ";
        }
        file << std::endl;

        file << "E: ";
        for (int e : node.E)
        {
            file << e << " ";
        }
        file << std::endl;

        file << "Edges: ";
        for (const auto& edge : node.edges)
        {
            file << "(" << edge.first << "," << edge.second << ") ";
        }
        file << std::endl;

        file << std::endl; // 分隔不同的节点
    }

    file.close();
}

std::unordered_map<int, TreeNode> ReadTreeFromFile(const std::string& filename)  //从文件中读取tree结构
{
    cout << "tree is reading" << endl;
    std::unordered_map<int, TreeNode> tree;
    std::ifstream file(filename);

    if (!file.is_open())
    {
        std::cerr << "Error: Failed to open file for reading." << std::endl;
        return tree;
    }

    TreeNode node;
    std::string line;

    while (std::getline(file, line))
    {
        if (line.empty())
        {
            // 空行表示节点结束
            tree.insert(make_pair(node.id, node));
            node = TreeNode();
        }
        else
        {
            size_t pos = line.find(":");
            if (pos != std::string::npos)
            {
                std::string key = line.substr(0, pos);
                std::string value = line.substr(pos + 2); // 跳过冒号和空格

                if (key == "id")
                {
                    node.id = std::stoi(value);
                }
                else if (key == "K")
                {
                    node.K = std::stoi(value);
                }
                else if (key == "P")
                {
                    node.P = std::stoi(value);
                }
                else if (key == "C")
                {
                    size_t start = 0;
                    while (start < value.size())
                    {
                        size_t end = value.find(" ", start);
                        node.C.push_back(std::stoi(value.substr(start, end - start)));
                        if (end == std::string::npos)
                        {
                            break;
                        }
                        start = end + 1;
                    }
                }
                else if (key == "E")
                {
                    size_t start = 0;
                    while (start < value.size())
                    {
                        size_t end = value.find(" ", start);
                        node.E.push_back(std::stoi(value.substr(start, end - start)));
                        if (end == std::string::npos)
                        {
                            break;
                        }
                        start = end + 1;
                    }
                }
                else if (key == "Edges")
                {
                    size_t start = 0;
                    while (start < value.size())
                    {
                        size_t end = value.find(" ", start);
                        std::string edge_str = value.substr(start, end - start);
                        size_t comma_pos = edge_str.find(",");
                        int first = std::stoi(edge_str.substr(1, comma_pos - 1));
                        int second = std::stoi(edge_str.substr(comma_pos + 1, edge_str.size() - comma_pos - 2));
                        node.edges.push_back(std::make_pair(first, second));

                        if (end == std::string::npos)
                        {
                            break;
                        }
                        start = end + 1;
                    }
                }
            }
        }
    }

    file.close();
    cout << "finish reading" << endl;
    return tree;
}

vector<TreeNode> BuildTCT(vector<pair<int, int>>& edges, Graph& G, TreeNode* RootNode, vector<pair<int, int>>& hull_pair)   //   一个三角形联通图对应一个树结构   edges中存储有三角形联通图的所有边
{
    // cout << "第" << a << "个树节点   " << "要处理的边数:" << edges.size() << endl;
     //a++;
    vector<TreeNode> Tree;         //包含所有树节点的树  
    if (edges.size() == 0)//若图为空，则直接返回空树
    {
        return Tree;
    }
    int K_min = G.trussness[G.edge.find(edges[0])->second]; //初始化最小值
    for (int i = 0; i < edges.size(); i++)  //计算trussness的最小值
    {

        if (G.trussness[G.edge.find(edges[i])->second] < K_min)
        {
            K_min = G.trussness[G.edge.find(edges[i])->second];
        }

    }
    //cout << K_min << endl;
    TreeNode node;         //新建一个树节点
    if ((*RootNode).E.size() == 0)//若传入的根节点为空，则表示该节点为根节点  
    {

        node.P = -1;  //表示该节点为根节点
        node.K = K_min;
        vector<pair<int, int>> delete_edges;

        for (int i = 0; i < edges.size(); i++)     //将trussness=k_min的边插入到node中
        {
            int eid = G.edge.find(edges[i])->second;
            if (G.trussness[eid] == K_min)
            {
                node.E.push_back(eid);
                node.edges.push_back(edges[i]);
                // node.layer_classify[hull_pair[eid].second].push_back(eid);
                delete_edges.push_back(edges[i]);  //将要删除的边暂存,存的是边

            }
        }
        int id = G.edge.find(delete_edges[0])->second;   //记录最小值
        //删除树节点node中的边

        for (int i = 0; i < delete_edges.size(); i++)
        {
            int eid = G.edge.find(delete_edges[i])->second;
            edges.erase(std::remove(edges.begin(), edges.end(), delete_edges[i]), edges.end());
            if (eid < id)
            {
                id = eid;
            }
        }

        //cout << edges.size() << endl;
        node.id = id;

        Tree.push_back(node);         //将该树节点加入到结果集中

        //重新计算剩余部分的三角形联通图
        vector<vector<pair<int, int>>> TCCP;       //递归计算
        TCCP = Triangle_Connected_Component(G, edges);
        //cout << TCCP.size() << endl;
        vector<TreeNode> buffer;

        //cout << "第" << a << "层递归"<<endl;
        a++;
        for (int i = 0; i < TCCP.size(); i++)
        {
            buffer = BuildTCT(TCCP[i], G, &node, hull_pair);
            if (buffer.size() != 0)
            {
                Tree.insert(Tree.end(), buffer.begin(), buffer.end());
            }
        }

    }
    else   //传入的根节点非空，表示新构造的节点不是根节点
    {
        node.P = (*RootNode).id;     //父节点
        node.K = K_min;

        vector<pair<int, int>> delete_edges;
        for (int i = 0; i < edges.size(); i++)    //将trussness=k_min的边插入到node中
        {
            int eid = G.edge.find(edges[i])->second;
            if (G.trussness[eid] == K_min)
            {
                node.E.push_back(eid);
                node.edges.push_back(edges[i]);
                // node.layer_classify[hull_pair[eid].second].push_back(eid);
                delete_edges.push_back(edges[i]);  //将要删除的边暂存

            }

        }
        int id = G.edge.find(delete_edges[0])->second;   //记录最小值
        for (int i = 0; i < delete_edges.size(); i++)
        {
            int eid = G.edge.find(delete_edges[i])->second;
            edges.erase(std::remove(edges.begin(), edges.end(), delete_edges[i]), edges.end());
            if (eid < id)
            {
                id = eid;
            }
        }

        //cout << edges.size() << endl;

        node.id = id;

        (*RootNode).C.push_back(id);


        Tree.push_back(node);         //将该树节点加入到结果集中

        //重新计算剩余部分的三角形联通图
        vector<vector<pair<int, int>>> TCCP;       //递归计算
        TCCP = Triangle_Connected_Component(G, edges);
        vector<TreeNode> buffer;
        //cout << TCCP.size() << endl;

        //cout << "第" << a << "层递归" << endl;
        a++;
        for (int i = 0; i < TCCP.size(); i++)
        {
            buffer = BuildTCT(TCCP[i], G, &node, hull_pair);
            if (buffer.size() != 0)
            {
                Tree.insert(Tree.end(), buffer.begin(), buffer.end());
            }

        }

    }
    return Tree;
}

vector<int> Get_treenode_containing_e(std::unordered_map<int, TreeNode>& Tree, Graph &G)  // 获取每条边所在的treenode id                              //获得数据结构:包含边e的树id
{
    //auto aaaa = std::chrono::high_resolution_clock::now();
    //cout << "fffkcu" << endl;
    vector<int> res(G.m+1);   //初始化一个大小为图的边数量的res集合
    for (const auto& pair : Tree)
    {
        for (int j = 0; j < pair.second.E.size(); j++)
        {
            res[pair.second.E[j]] = pair.first;

        }
    }

    //auto aaa = std::chrono::high_resolution_clock::now();
    //cout << "containint e:" << std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count()<< endl;
    return res;

}

vector<pair<vector<int>, vector<int>>> GET_SLA_PLA(vector<int> node_containing_e, Graph &G)
{
    //auto aaaa = std::chrono::high_resolution_clock::now();
    vector<pair<vector<int>, vector<int>>> res(G.m);    //存储结果的vector

    //vector<std::unordered_set<int>> neig = G.neighbor_hash;
    for (int i = 0; i < G.m; i++)
    {
        if (G.trussness[i] == INF) continue;

        int x = G.edge2[i].first;
        int y = G.edge2[i].second;

        //if (G.neighbor[x].size() > G.neighbor[y].size())   //比较两者度数，把邻居数量多的赋给x
       // {
          //  int t = x;
          //  x = y;
          //  y = t;
       // }
        for (auto iter = G.common_neighbor[G.edge2[i]].begin(); iter != G.common_neighbor[G.edge2[i]].end(); iter++)
        {
            int w = *iter;
            //if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())  //找到三角形
        //for (int j = 0; j < G.neighbor[x].size(); j++)   //将包含anchor的三角形的边按树结构分类
        //{
            //int w = G.neighbor[x][j];
            //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
            {
                int eid_1 = G.edge[pair<int, int>(x, w)];
                int eid_2 = G.edge[pair<int, int>(y, w)];

                if (G.trussness[eid_1] >= G.trussness[i])
                {
                    if (G.trussness[eid_2] >= G.trussness[i])
                    {
                        if (G.trussness[eid_1] != INF && find(res[i].first.begin(), res[i].first.end(), node_containing_e[eid_1]) == res[i].first.end())
                            res[i].first.push_back(node_containing_e[eid_1]);
                        if (G.trussness[eid_2] != INF && find(res[i].first.begin(), res[i].first.end(), node_containing_e[eid_2]) == res[i].first.end())
                            res[i].first.push_back(node_containing_e[eid_2]);
                    }

                }
                if (G.trussness[eid_1] < G.trussness[i])
                {
                    if (G.trussness[eid_2] < G.trussness[i])
                    {
                        if (min(G.trussness[eid_1], G.trussness[eid_2]) == G.trussness[eid_1] && find(res[i].second.begin(), res[i].second.end(), node_containing_e[eid_1]) == res[i].second.end())
                        {
                            res[i].second.push_back(node_containing_e[eid_1]);
                        }
                        if (min(G.trussness[eid_1], G.trussness[eid_2]) == G.trussness[eid_2] && find(res[i].second.begin(), res[i].second.end(), node_containing_e[eid_2]) == res[i].second.end())
                        {
                            res[i].second.push_back(node_containing_e[eid_2]);
                        }


                    }

                }
                if (G.trussness[eid_1] >= G.trussness[i] && G.trussness[eid_2] < G.trussness[i] && find(res[i].second.begin(), res[i].second.end(), node_containing_e[eid_2]) == res[i].second.end())  //trussness一大一小
                {
                    res[i].second.push_back(node_containing_e[eid_2]);
                }
                if (G.trussness[eid_2] >= G.trussness[i] && G.trussness[eid_1] < G.trussness[i] && find(res[i].second.begin(), res[i].second.end(), node_containing_e[eid_1]) == res[i].second.end())  //trussness一大一小
                {
                    res[i].second.push_back(node_containing_e[eid_1]);
                }

            }
        }
    }
    //auto aaa = std::chrono::high_resolution_clock::now();
   // cout << "get SLA_PLA:" << std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count() << endl;
    return res;
}

vector<unordered_map<int, vector<int>>> Get_LA(Graph& G, vector<int> containing_e)   //获取所有边的triangle  neighbor
{
    //auto aaaa = std::chrono::high_resolution_clock::now();
    vector<unordered_map<int, vector<int>>> res(G.m);

   // vector<std::unordered_set<int>> neig = G.neighbor_hash;
    for (int i = 0; i < G.m; i++)
    {
        //vector<bool> exist(G.m,false); 
        if (G.trussness[i] == INF) continue;  //已经anchor的边不处理
        int x = G.edge2[i].first;
        int y = G.edge2[i].second;
        //if (G.neighbor[x].size() < G.neighbor[y].size())   //比较两者度数，把邻居数量多的赋给x
        //{
           // int t = x;
           // x = y;
           // y = t;
       // }
        //vector<int> commonneighbor = findCommonNeighbors(G.neighbor_hash, x, y);

        //for (auto iter = G.common_neighbor[G.edge2[i]].begin(); iter != G.common_neighbor[G.edge2[i]].end(); iter++)  //逐个处理三角形
        //{
        //    int w = *iter;
           // if (neig[y].find(w) != neig[y].end())
        for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
        {
            int w = G.neighbor[x][i];
            if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
            {

                int eid1 = G.edge.find(pair<int, int>(x, w))->second;
                int eid2 = G.edge.find(pair<int, int>(y, w))->second;

                if (G.trussness[i] != INF)
                    res[i][containing_e[eid1]].push_back(eid1);

                if (G.trussness[i] != INF)
                    res[i][containing_e[eid2]].push_back(eid2);

                if (G.trussness[eid1] != INF)
                    res[eid1][containing_e[i]].push_back(i);

                if (G.trussness[eid1] != INF)
                    res[eid1][containing_e[eid2]].push_back(eid2);

                if (G.trussness[eid2] != INF)
                    res[eid2][containing_e[eid1]].push_back(eid1);

                if (G.trussness[i] != INF)
                    res[eid2][containing_e[i]].push_back(i);

            }
        }
        //neig[x].erase(y);
        //neig[y].erase(x);
    }

    //auto aaa = std::chrono::high_resolution_clock::now();
    //cout << "get LA:" << std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count() << endl;
    return res;
}

TreeNode get_node(vector<TreeNode>& Tree, int id)
{
    TreeNode node;
    for (int i = 0; i < Tree.size(); i++)
    {
        if (Tree[i].id == id)
        {
            node = Tree[i];
        }
    }
    return node;
}

vector<int> Tree_based_greedy(Graph& G, int b)
{
    vector<int> anchor_set;
    TreeNode rootnode;


  


    cout << "tree is constructing" << endl;
    vector<vector<pair<int, int>>> TCCP = Triangle_Connected_Component(G, G.edge2);  //计算三角形联通图
    std::unordered_map<int, TreeNode> Tree;

    for (int i = 0; i < TCCP.size(); i++)
    {
        //vector<TreeNode> subTree=BuildTCT(TCCP[i],G,&rootnode,hull_pair);
        //subTree = Init_Tree(subTree);
        //Tree.insert(Tree.end(),subTree.begin(), subTree.end());
    }



  


    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);  //获取树的一些信息

    auto  graph_reading_time = 0;   //存储从树结构中读取构建子图所用的总时间

    auto follower_compution_time = 0;   //存储根据子图计算跟随着所用的总时间

    while (b > 0)  //每次选择一条followers最多的边
    {
        int select;
        int max = 0;
        for (int i = 0; i < G.m; i++)   //一次计算一条边的followers数量
        {
            cout << i << endl;
            vector<int> anchor_buffer;
            Graph sub;

           

            vector<pair<int, int>> edge_buffer;  //存储子图
            vector<int> visited;   //存储已经访问过的树节点，避免重复存储

            TreeNode node_buffer_1 = Tree.find(containing_e[i])->second;// get_node(Tree, containing_e[i]);
            edge_buffer.insert(edge_buffer.end(), node_buffer_1.edges.begin(), node_buffer_1.edges.end());   //将边本身所在的node存入
            visited.push_back(node_buffer_1.id);


            for (int j = 0; j < SLA_PLA[i].first.size(); j++)  //初始化子图  然后对子图进行truss decomposition。
            {

                queue<TreeNode> Q;  //广度访问Tree

                Q.push(Tree.find(SLA_PLA[i].first[j])->second); //get_node(Tree, SLA_PLA[i].first[j])
                while (Q.size() != 0)                                      //把所有SLA（e）的子节点存储
                {
                    TreeNode node;
                    node = Q.front();
                    edge_buffer.insert(edge_buffer.end(), node.edges.begin(), node.edges.end());
                    visited.push_back(node.id);
                    Q.pop();
                    for (int k = 0; k < node.C.size(); k++)
                    {
                        TreeNode node_buffer_2 = Tree.find(node.C[k])->second; //get_node(Tree, node.C[k]);
                        if (find(visited.begin(), visited.end(), node_buffer_2.id) == visited.end())   //未访问过该树节点
                            Q.push(node_buffer_2);
                    }
                }
            }

            sub.Init_Graph(edge_buffer);  //用边初始化图

            int anchorid = sub.edge.find(pair<int, int>(G.edge2[i].first, G.edge2[i].second))->second;
            anchor_buffer.push_back(anchorid);


           

           


            int before_anchor = 0;
            for (int k = 0; k < sub.trussness.size(); k++)      //计算anchor 前 trussness变化
            {
                if (k != anchorid)
                {
                    before_anchor = before_anchor + sub.trussness[k];
                }

            }



            vector<int> res = sub.computetruss(anchor_buffer);
            int after_anchor = 0;
            for (int k = 0; k < sub.trussness.size(); k++)      //计算anchor 后trussness变化
            {
                if (k != anchorid)
                {
                    after_anchor = after_anchor + res[k];
                }
            }
            if (after_anchor - before_anchor > max)
            {
                max = after_anchor - before_anchor;
                select = i;
            }

            if (after_anchor - before_anchor > 0)
            {
                cout << "第" << i << "条边的followers数量是" << after_anchor - before_anchor << endl;
            }

           
        }


        b--;

        //调整anchor一条边后的树结构
    }

  

    return anchor_set;


}

vector<pair<int, int>> get_hull_pair(Graph& G, int(*max))    //返回图中所有边的hull_pair
{
    auto time = 0;
    auto start = std::chrono::high_resolution_clock::now();
    
    
    vector<pair<int, int>> res(G.m);                 //存储结果集

    //vector<pair<int, int>> edges = G.edge2;     //复制边

    vector<int> sup = G.sup;

    vector<bool> del(G.m, false);    //标明该边是否被删除
  
    //for (int k = 3; k <= G.maxTrussness + 1; k++)
    //auto start = std::chrono::high_resolution_clock::now();
    for (int k = 3; k <= G.Truss_Table.size(); k++)
    {

    

        std::unordered_set<int> K_hull;
        K_hull.insert(G.Truss_Table[k - 1].begin(), G.Truss_Table[k - 1].end());   //得到k-1 hull 的所有边的边标号

        int layer = 1;      //记录层数
       // auto start = std::chrono::high_resolution_clock::now();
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

            //调整受影响的边支持度
            while (Q.size() > 0)
            {
                int a = Q.front();
                K_hull.erase(a);
                del[a] = true;    //该边标记为删除

                Q.pop();



                int x = G.edge2[a].first;
                int y = G.edge2[a].second;


               // if (G.neighbor[x].size() > G.neighbor[y].size()) {
                  //  int t = x;
                   // x = y;
                  //  y = t;
                //}

                for (auto iter = G.common_neighbor[pair<int,int>(x,y)].begin(); iter != G.common_neighbor[pair<int, int>(x, y)].end(); iter++)   //计算受到影响的sup
                {
                    int w = *iter;
                //for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
                //{
                    //int w = G.neighbor[x][i];
                 
                    int e1 = G.edge[pair<int, int>(x, w)];
                    if (del[e1] == true) continue;         //若一条边已被删除，则什么都不做
                   
                    //if (neighbor_hash[y].find(*iter) != neighbor_hash[y].end())    //找到公共点，一个三角形
                    //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
                    {
                        int e2 = G.edge[pair<int, int>(y, w)];
                        if (del[e2] == true) continue;      //边被删除，则表示该三角形已经不存在
                        sup[e2]--;

                        //e = G.edge[pair<int, int>(x, w)];
                        sup[e1]--;

                    }
                   

                }
            
               // neighbor_hash[x].erase(y);
               // neighbor_hash[y].erase(x);

            }

          
            layer++;

        }
       // auto end = std::chrono::high_resolution_clock::now();
       // time = time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        //cout << "time" << time << endl;
        if (layer > (*max))
        {
            (*max) = layer;
        }

    }
    //cout << time << endl;

    //cout << "time" << time << endl;
   
    return res;
}

struct Edge {
    int id;
    int layer;
    bool operator<(const Edge& other) const {
        return layer > other.layer;
    }
};

inline int get_support_upper_bound_right(Graph& G, int eid, vector<pair<int, int>>& hull_pair, std::unordered_set<int>& suv, bool *discard)     //计算支持度上界
{
   
    
    pair<int, int> edge = G.edge2[eid];   //获取边

    int trussness_eid = hull_pair[eid].first;
    int layer_eid = hull_pair[eid].second;

    int x = edge.first;
    int y = edge.second;
    //cout << eid << endl;
   // if (G.neighbor[x].size() > G.neighbor[y].size()) {
     //   int t = x;
    //    x = y;
   //     y = t;
   // }
    int sup_upper = 0;


 
    //std::unordered_set<int> comm = G.common_neighbor[edge];
   

    //for (auto iter = comm.begin(); iter != comm.end();iter++)    // 遍历该边的所有公共邻居
    //{
    //    //cout << comm.size() << endl;
    //    int w = *iter;    //w为点x的一个邻居
    //    //if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())    //找到一个三角形
    //for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    //{
        //int w = G.neighbor[x][i];
    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)    // 遍历该边的所有公共邻居
    {
        //    //cout << comm.size() << endl;
        int w = *iter;
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        {
      
            int eid1 = G.edge[pair<int, int>(x, w)];

            int eid2 = G.edge[pair<int, int>(y, w)];

           

            bool inner_1 = false;    //标注其他两条边是否是内层边
            bool suv_1 = false;      //是否是生存的边
            int trussness_eid1 = hull_pair[eid1].first;
            //if (trussness_eid1 < trussness_eid) continue;
            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;
            //if (trussness_eid2 < trussness_eid) continue;
            int layer_eid2 = hull_pair[eid2].second;


            if ((trussness_eid1 > trussness_eid) || (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) && discard[eid1] == false)) inner_1 = true;
            if (suv.find(eid1) != suv.end()) suv_1 = true;









            if ((trussness_eid2 > trussness_eid) || (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) && discard[eid2] == false)) inner_2 = true;
            if (suv.find(eid2) != suv.end()) suv_2 = true;




            if ((inner_1 || suv_1) && (inner_2 || suv_2))             //两条边都满足，则support upperbound++
            {
                sup_upper++;
            }
           
        }
    }
  
    return sup_upper;
}
//TriangleSet Tri;  //存放broken的三角形
inline void shrink_windows_right(Graph& G, int discard_edge, std::unordered_set<int>* suv, bool* discard, int* sup, vector<pair<int, int>>& hull_pair, int K, int anchor_edge, vector<bool>(*used_to_suv), vector<bool>(*proccessed), TriangleSet* Tri)  //递归方式调整存活的边的support。  //没有bug的版本
{

    pair<int, int> edge = G.edge2[discard_edge];   //获取边
    int x = edge.first;
    int y = edge.second;
    //if (G.neighbor[x].size() > G.neighbor[y].size()) {
        //int t = x;
        //x = y;
        //y = t;
   // }
   // std::unordered_set<int> comm = G.common_neighbor[edge];
   // vector<bool> visit(G.n + 1, false);

    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)  // 遍历该边的所有公共邻居
    {
        int w = *iter;    //w为点x的一个邻居
    //for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    //{
        //int w = G.neighbor[x][i];
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
            //visit[w] == true;
             // if (discard[e1] == true&&(*proccessed)[e1]==false) continue;   //若边已经被discrd，则该三角形不用处理
            // if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())    //找到一个三角形
        {
            //int fuck = 0;   //测试有没有情况执行了两次  


            int e1 = G.edge[pair<int, int>(x, w)];
            int e2 = G.edge[pair<int, int>(y, w)];

            // if (G.trussness[e1] < G.trussness[anchor_edge] || G.trussness[e2] < G.trussness[anchor_edge]) continue;

            //if((discard[e2] == true && (*proccessed)[e2] == true) || (discard[e1] == true && (*proccessed)[e1] == true)) continue;
           /* if ((discard[e1] == true || discard[e2] == true))
            {
                if (discard[e1] == true &&(*used_to_suv)[e1]==true&&((*proccessed)[e1] == true)&& visit[w] == true) continue;

                if (discard[e2] == true &&(*used_to_suv)[e2]==true&&((*proccessed)[e2] == true)&& visit[w] == true) continue;
            }*/
            auto start2000 = std::chrono::high_resolution_clock::now();
            if ((*Tri).exists(x, y, w) == true) continue;//存储访问过的三角形)
            auto end2000 = std::chrono::high_resolution_clock::now();
            tri_search_time=tri_search_time+ std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();

            if (!((discard[e2] == true && (*proccessed)[e2] == false) || (discard[e1] == true && (*proccessed)[e1] == false)))
            {
                //if(discard[e1]==false&& (*proccessed)[e1] == false&& discard[e2] == true && (*proccessed)[e2] == false)

                if (hull_pair[e1].first > hull_pair[e2].first)  //e1 是trussness小的那条边
                {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;       //交换值
                }



                if (hull_pair[e1].first == hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)   //三条边trussness都相同的情况
                {




                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second <= hull_pair[discard_edge].second)//其他两条边层数相同并且在discard edge 外层 或本层
                    {
                        if (hull_pair[e1].second < hull_pair[e2].second)    //若两条边layer有大有小，且e1是小的那个  //则只处理e1
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && discard[e2] == false)  //两条边都suv的情况下，都处理
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout <<discard_edge<< "  discard   " << e1 <<"   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                                if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                                {
                                    sup[e2]--;
                                    auto start2000 = std::chrono::high_resolution_clock::now();
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    auto end2000 = std::chrono::high_resolution_clock::now();
                                    tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                    if (sup[e2] < K - 1)
                                    {
                                        fuck++;
                                        (*used_to_suv)[e2] = true;
                                        discard[e2] = true;
                                        (*suv).erase(e2);
                                        //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                        shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);

                                    }
                                    continue;
                                }

                            }

                            //if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && discard[e1] == true && (*suv).find(e2) != (*suv).end()) //新情况
                            if((*used_to_suv)[e1]==true&& discard[e1] == true && (*suv).find(e2) != (*suv).end())
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                            }

                            if ((*used_to_suv)[e2] == true && discard[e2] == true && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second)    //若两条边layer有大有小，且e2是小的那个  //则只处理e2
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && discard[e1] == false)
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 <<"   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                                if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                                {
                                    sup[e1]--;
                                    auto start2000 = std::chrono::high_resolution_clock::now();
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    auto end2000 = std::chrono::high_resolution_clock::now();
                                    tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                    if (sup[e1] < K - 1)
                                    {
                                        fuck++;
                                        (*used_to_suv)[e1] = true;
                                        discard[e1] = true;
                                        (*suv).erase(e1);
                                        //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                        shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                        //continue;
                                    }
                                    continue;
                                }

                            }

                            if ((*used_to_suv)[e2] == true && discard[e2] == true && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                            }

                            if ((*used_to_suv)[e1] == true && discard[e1] == true && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                }
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && discard[e1] == false && discard[e2] == false)//如果两条边层数相同
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                    // continue;
                                }

                            }
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);

                                }
                                continue;

                            }


                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && (*used_to_suv)[e1] == true)//新情况
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);

                                }
                                continue;

                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && (*used_to_suv)[e2] == true)//新情况
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);

                                }
                                continue;

                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，e1在discard或更外层，e2在更内层
                    {



                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && discard[e2] == false)
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //continue;
                            }

                        }

                        if ((*suv).find(e2) != (*suv).end() && (*used_to_suv)[discard_edge] == true && ((*suv).find(e1) != (*suv).end() || (*used_to_suv)[e1] == true))
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);

                                }
                                continue; // linux上跑由于edge处理顺序不一致，不加这个会出错
                            }
                        }

                        if ((*suv).find(e2) == (*suv).end() && (*used_to_suv)[discard_edge] == true && (*used_to_suv)[e2] == true && (*suv).find(e1) != (*suv).end())//新情况
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }
                        }


                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second && hull_pair[e1].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，一个在discard或更外层，一个在更内层
                    {


                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && discard[e1] == false)
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }

                        }

                        if ((*suv).find(e1) != (*suv).end() && (*used_to_suv)[discard_edge] == true && ((*suv).find(e2) != (*suv).end() || (*used_to_suv)[e2] == true))
                        {
                            if ((*suv).find(e1) != (*suv).end())
                            {
                                sup[e1]--;
                                auto start2000 = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                auto end2000 = std::chrono::high_resolution_clock::now();
                                tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                    //  continue;
                                }
                                continue; //new
                            }
                        }

                        if ((*suv).find(e1) == (*suv).end() && (*used_to_suv)[discard_edge] == true && (*used_to_suv)[e1] == true && (*suv).find(e2) != (*suv).end())//新情况
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }
                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true && discard[e1] == false && discard[e2] == false)   //都在内层
                    {
                        if ((*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }

                        }
                        if ((*suv).find(e2) != (*suv).end())
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                // cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //continue;
                            }
                            continue;//new

                        }

                    }  //??

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//新情况
                    {
                        if (((*used_to_suv))[e1] == true && (*suv).find(e2) != (*suv).end())  //新情况
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //  continue;
                            }
                        }
                        if (((*used_to_suv))[e2] == true && (*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }
                        }
                    }

                }

                if (hull_pair[e1].first < hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)  //有一条边trussness更大
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //  continue;
                            }

                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && (*used_to_suv)[discard_edge] == true && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //  continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }

                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows_right(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                // continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //  continue;
                            }

                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            auto start2000 = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            auto end2000 = std::chrono::high_resolution_clock::now();
                            tri_search_time = tri_search_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows_right(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri);
                                //  continue;
                            }

                        }
                    }
                }
            }







        }


        //visit[w] = true;
    }

    (*proccessed)[discard_edge] = true;

}

inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_right(Graph& G, int& anchor_edge, std::unordered_map<int, TreeNode>& TCT, vector<int>& containing_e, vector<pair<int, int>>& hull_pair, int& max_layer, std::unordered_set<int>& reuseable_node)    //找某一条anchor edge的followers
{


    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;
    TriangleSet Tri;
    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类

    map<int, priority_queue<Edge>> classified_edges;   //第一个值为tree的id  第二个为对应layer层 的边集合

    bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(containing_e[anchor_edge]) == classified_edges.end())   //若map中没有
                    {
                        
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[containing_e[anchor_edge]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[anchor_edge]].push(e1);  //将该边存入对应队列
                        classified_edges[containing_e[anchor_edge]].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(containing_e[anchor_edge]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
             
                        classified_edges[containing_e[anchor_edge]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[anchor_edge]].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(containing_e[e_1]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[containing_e[e_1]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_1]].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(containing_e[e_2]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[containing_e[e_2]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_2]].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(containing_e[e_1]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[containing_e[e_1]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_1]].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path
    
    //bool discard[G.m];
    //bool visited[G.m];
    
    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;
  
    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {

        
        int treeid = iter->first;   //得到treeid
        if (reuseable_node.find(treeid) != reuseable_node.end()) continue;

        
        //TreeNode node;
      
           //node= TCT.find(treeid)->second;
          // a++;
      
        
        //if (!classified_edges[treeid].empty())
        
           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
            int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
            bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);  
            bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
            //bool* discard = new bool[size]();
            //bool* visited = new bool[size]();      //标记该边是否处理过
            //int* s = new int[size]();
           // std::fill(discard, discard + G.m+1, false);
           // std::fill(visited, visited + G.m+1, false);
           // std::fill(s, s + 100, 0);
      

      
            visited[anchor_edge] = true;
            suv.insert(anchor_edge);   //设置anchor edge为存活.
            //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0
            
         
            //进行layer by layer search
            

                int K;
              
                //priority_queue<Edge> Q;
                K = G.trussness[classified_edges[treeid].top().id];
               
                while (classified_edges[treeid].size() != 0)
                {

                    int e = classified_edges[treeid].top().id;
                    classified_edges[treeid].pop();



                    // cout << e << endl;
                    //auto start_SLA = std::chrono::high_resolution_clock::now();
                    int sup = get_support_upper_bound_right(G, e, hull_pair, suv, discard);
                    //auto end_SLA = std::chrono::high_resolution_clock::now();
                    //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



                    if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
                    {
            
                       // auto start_SLA = std::chrono::high_resolution_clock::now();
                        if (visited[e] == false)             //防止重复计算
                        {
                            suv.insert(e);                     //加入suv集合
                            //计算strong triangle
                            s[e] = sup;
                            int u = G.edge2[e].first;
                            int v = G.edge2[e].second;

                            //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                            //{
                               // int t = v;
                              //  v = u;
                               // u = t;
                            //}
                            //vector<pair<int, int>> del;
                            
                            //for (auto ite = G.common_neighbor[pair<int,int>(u,v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                            //{
                            //    int w = *ite;
                                //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                            for (int i = 0; i < G.neighbor[u].size(); i++)   //将包含anchor的三角形的边按树结构分类
                            {
                                int w = G.neighbor[u][i];
                                if (G.edge.find(pair<int, int>(v, w)) != G.edge.end())   //找到一个三角形
                                {
                                    int e_1 = G.edge[pair<int, int>(u, w)];
                                    int e_2 = G.edge[pair<int, int>(v, w)];


                                    

                                    if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                                    {
                                        int temp = e_1;
                                        e_1 = e_2;
                                        e_2 = temp;       //交换值
                                    }
                                    Edge e1, e2;
                                    e1.id = e_1;
                                    e1.layer = hull_pair[e_1].second;
                                    e2.id = e_2;
                                    e2.layer = hull_pair[e_2].second;

                                    if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                                    {
                                        if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                        {
                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);  //将该边存入对应队列
                                            }

                                            if (visited[e_2] == false && ifexist[e_2] == false)
                                            {
                                                ifexist[e_2] = true;
                                                classified_edges[treeid].push(e2);  //将该边存入对应队列
                                            }
                                        }

                                        if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && discard[e_1] == false)   //weak triangle 的情况
                                        {
                                            if (visited[e_2] == false && ifexist[e_2] == false)
                                            {
                                                ifexist[e_2] = true;
                                                classified_edges[treeid].push(e2);  //将该边存入对应队列
                                            }

                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);
                                            }

                                        }

                                        if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && discard[e_2] == false)   //weak triangle 的情况
                                        {
                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);  //将该边存入对应队列
                                            }
                                            if (visited[e_2] == false && ifexist[e_2] == false)
                                            {
                                                ifexist[e_2] = true;
                                                classified_edges[treeid].push(e2);
                                            }

                                        }

                                        if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && discard[e_1] == false)
                                        {
                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);
                                            }

                                            if (visited[e_2] == false && ifexist[e_2] == false)
                                            {
                                                ifexist[e_2] = true;
                                                classified_edges[treeid].push(e2);
                                            }

                                        }
                                    }

                                    if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                                    {
                                        if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                        {
                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);  //将该边存入对应队列
                                            }

                                        }

                                        if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                        {
                                            if (visited[e_1] == false && ifexist[e_1] == false)
                                            {
                                                ifexist[e_1] = true;
                                                classified_edges[treeid].push(e1);  //将该边存入对应队列
                                            }

                                        }
                                    }


                                }       //找三角形

                            }
                            

                            visited[e] = true;
                            // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                        }
                        //auto end_SLA = std::chrono::high_resolution_clock::now();

                        



                    }

                    else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
                    {
                        
                        discard[e] = true;   //不满足supportcheck的边将被丢弃
                        s[e] = -1;  //设置为丢弃
                        // cout << e << endl;
                         //vector<bool> proccessed(G.m, false);
                       
                        vector<bool> used_to_suv(G.m+1,false);
                        vector<bool> proccessed(G.m+1,false);
                        //memset(used_to_suv, false, sizeof(used_to_suv));
                        //memset(proccessed, false, sizeof(proccessed));
                        
                        // cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                        auto start_SLA = std::chrono::high_resolution_clock::now();
                        shrink_windows_right(G, e, &suv, discard, s, hull_pair, K, anchor_edge, &used_to_suv, &proccessed,&Tri);
                       
                        auto end_SLA = std::chrono::high_resolution_clock::now();
                        shrink_time = shrink_time + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();

                        auto start2000 = std::chrono::high_resolution_clock::now();
                        Tri.clear();
                        auto end2000 = std::chrono::high_resolution_clock::now();
                        tri_time = tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end2000 - start2000).count();
                        
                        //更新因为discard边而受到影响的support.

                    }

                
               
              

            }
          



           
            for (auto it = suv.begin(); it != suv.end(); it++)
            {
                if ((*it) != anchor_edge)
                    res[treeid].push_back(*it);
                // cout << "follower:" << k << endl;
            }


          
            suv.clear();
            munmap(discard, size * sizeof(bool));
            munmap(visited, size * sizeof(bool));
            munmap(s, size * sizeof(int));
            //delete[] discard;
            //delete[] visited;
            //delete[] s;



    }
   
    munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;
    return res;
}

struct routesize
{
    int size;
    int edge_id;
};

bool routecmp(const routesize& a, const routesize& b) {
    return a.size > b.size; // 按照 size 升序排序
}

int Get_route_size(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer)
{
    long long current_size = 0;
    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;
    TriangleSet Tri;
    int res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类


    map<int, priority_queue<Edge>> classified_edges;   //第一个值为tree的id  第二个为对应layer层 的边集合

    //bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;
    //auto start10 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //auto end10 = std::chrono::high_resolution_clock::now();
    //classified_edges_time = classified_edges_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();
    //广度搜索每个树节点的path




    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    //std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {


        int treeid = iter->first;   //得到treeid
        //if (reuseable_node.find(treeid) != reuseable_node.end()) continue;


        //TreeNode node;

           //node= TCT.find(treeid)->second;
          // a++;


        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        //int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
       // std::fill(discard, discard + G.m+1, false);
       // std::fill(visited, visited + G.m+1, false);
       // std::fill(s, s + 100, 0);



        Marks::visited[anchor_edge] = Marks::visited_mark;
        //suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search


        int K;

        //priority_queue<Edge> Q;
        K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[treeid].size() != 0)
        {

            int e = classified_edges[treeid].top().id;
            classified_edges[treeid].pop();

            res++;
            current_size++;
            // cout << e << endl;
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            //int sup = get_support_upper_bound(G, e, hull_pair, suv);
            // auto end_SLA = std::chrono::high_resolution_clock::now();
             //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            //if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {

                // auto start_SLA = std::chrono::high_resolution_clock::now();
                if (Marks::visited[e] != Marks::visited_mark)             //防止重复计算
                {
                    //suv.insert(e);                     //加入suv集合
                    //计算strong triangle
                    //Marks::s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;

                    for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                    //for (int i = 0; i < G.neighbor[u].size(); i++)   //将包含anchor的三角形的边按树结构分类
                    //{
                        //int w = G.neighbor[u][i];
                        //if (G.edge.find(pair<int, int>(v, w)) != G.edge.end())   //找到一个三角形
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())
                        {
                            int e_1 = G.edge[pair<int, int>(u, w)];
                            int e_2 = G.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && Marks::discard[e_2] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }


                    Marks::visited[e] = Marks::visited_mark;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();

            }
        }







        //suv.clear();
        Marks::discard_mark++;
        //munmap(discard, size * sizeof(bool));
        Marks::visited_mark++;
        //munmap(visited, size * sizeof(bool));
        //munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;



    }
    Marks::ifexist_mark++;

    if (current_size < minmal_route_size) //统计路径的长度
        minmal_route_size = current_size;

    if (current_size > maximal_route_size)
        maximal_route_size = current_size;

    sum_size = sum_size + current_size;

    return res;
}

int Get_route_size_old(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer)
{

    int res = 0;
    int current_size = 0;

    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;

    //std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类


    map<int, priority_queue<Edge>> classified_edges;   //第一个值为k 第二个为对应layer层 的边集合

    bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path




    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个heap
    {


        //int heapid = iter->first;   //得到treeid
       // if (reuseable_node.find(treeid) != reuseable_node.end()) continue;


        //TreeNode node;

           //node= TCT.find(treeid)->second;
          // a++;


        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
       // std::fill(discard, discard + G.m+1, false);
       // std::fill(visited, visited + G.m+1, false);
       // std::fill(s, s + 100, 0);
       // auto end_SLA = std::chrono::high_resolution_clock::now();
        //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();

        //fuck++;
        visited[anchor_edge] = true;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search


        int K = iter->first;

        //priority_queue<Edge> Q;
        //K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();
            res++;

            current_size++;

            // cout << e << endl;
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            //int sup = get_support_upper_bound(G, e, hull_pair, suv, discard);
            //auto end_SLA = std::chrono::high_resolution_clock::now();
            //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            //if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {

                // auto start_SLA = std::chrono::high_resolution_clock::now();
                if (visited[e] == false)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合
                    //计算strong triangle
                    //s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;

                    for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                        {
                            int e_1 = G.edge[pair<int, int>(u, w)];
                            int e_2 = G.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && discard[e_1] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }

                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && discard[e_2] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && discard[e_1] == false)
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }


                    visited[e] = true;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();





            }

            //else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            //{

            //    discard[e] = true;   //不满足supportcheck的边将被丢弃
            //    s[e] = -1;  //设置为丢弃
            //    // cout << e << endl;
            //     //vector<bool> proccessed(G.m, false);

            //    vector<bool> used_to_suv(G.m + 1, false);
            //    vector<bool> proccessed(G.m + 1, false);
            //    //memset(used_to_suv, false, sizeof(used_to_suv));
            //    //memset(proccessed, false, sizeof(proccessed));

            //    // cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
            //    shrink(G, e, &suv, discard, s, hull_pair, K, anchor_edge, &used_to_suv, &proccessed);



            //    //更新因为discard边而受到影响的support.

            //}





        }





        //for (auto it = suv.begin(); it != suv.end(); it++)
        //{
        //    if ((*it) != anchor_edge)
        //        res[K].push_back(*it);
        //    // cout << "follower:" << k << endl;
        //}



       // suv.clear();
        munmap(discard, size * sizeof(bool));
        munmap(visited, size * sizeof(bool));
        munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;
    }

    munmap(ifexist, size * sizeof(bool));
    ////delete[] ifexist;

    if (current_size < minmal_route_size) //统计路径的长度
        minmal_route_size = current_size;

    if (current_size > maximal_route_size)
        maximal_route_size = current_size;

    sum_size = sum_size + current_size;

    return res;
}


void tup(Graph &G)//找b个route size最大的边anchor
{
    Marks::init(G.m + 1000);
    int maxlayer = 0;
    vector<pair<int, int>> hp = get_hull_pair(G, &maxlayer);
    vector<routesize> rt;
    for (int i = 0; i < G.m; i++)
    {
        if (i % 1000000 == 0) cout << i << endl;
        routesize s;
        int size = Get_route_size_old(G, i, hp, maxlayer);
        s.edge_id = i; s.size = size;
        rt.push_back(s);
    }
    cout << "maximal_route_size" << maximal_route_size << endl;
    cout << "minmal_route_size" << minmal_route_size << endl;
    cout << "sum_size" << sum_size << endl;
    sort(rt.begin(), rt.end(), routecmp);






    for (int b = 100; b >= 100; b = b - 20)
    {
        int max = 0;
        int sum = 0;
#pragma omp parallel num_threads(15)
        {

#pragma omp for schedule(dynamic)
            for (int i = 0; i < 500; i++)
            {

                vector<int> anchorset;
                while (anchorset.size() < b)  //随机从path最大的边选b条
                {
                    std::random_device rd; // 获取随机数种子
                    std::mt19937 gen(rd()); // 使用梅森旋转算法
                    std::uniform_int_distribution<> distrib(0, G.m * 0.2); // 指定均匀分布范围

                    if (find(anchorset.begin(), anchorset.end(), rt[distrib(gen)].edge_id) == anchorset.end())
                        anchorset.push_back(rt[distrib(gen)].edge_id);
                }

                //计算followers
                vector<int> as;
                vector<int>trussness_before = G.computetruss(anchorset);
                vector<int> followers_after = compute_anchor_followers(G, anchorset, trussness_before);
#pragma omp critical
                {
                    cout << "followers number:" << followers_after.size() << endl;
                    sum = followers_after.size() + sum;
                    if (max < followers_after.size()) max = followers_after.size();
                }
            }
        }
        cout << "budget=" << b << endl;
        cout << "max=" << max << endl;
		cout << "average=" << (double)sum / 500 << endl;
    }



    //std::copy(rt.begin(), rt.begin() + b, anchorset.begin());


    //vector<int> trussness_after;




    //return anchorset;
}
//copy

long long hash_time = 0;
long long suv_time = 0;
long long init_time = 0;
long long boo_time = 0;
long long for_time = 0;
long long classified_edges_time = 0;

inline int get_support_upper_bound(Graph& G, int eid, vector<pair<int, int>>& hull_pair, std::unordered_set<int>& suv)     //计算支持度上界
{

    //auto start5 = std::chrono::high_resolution_clock::now();
    pair<int, int> edge = G.edge2[eid];   //获取边

    int trussness_eid = hull_pair[eid].first;
    int layer_eid = hull_pair[eid].second;

    int x = edge.first;
    int y = edge.second;
    //cout << eid << endl;
   // if (G.neighbor[x].size() > G.neighbor[y].size()) {
     //   int t = x;
    //    x = y;
   //     y = t;
   // }
    int sup_upper = 0;
    //auto end5 = std::chrono::high_resolution_clock::now();
   // init_time = init_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();


    //std::unordered_set<int> comm = G.common_neighbor[edge];
    //auto& comm = G.common_neighbor[edge];
    //auto start6 = std::chrono::high_resolution_clock::now();
    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end();iter++)    // 遍历该边的所有公共邻居
    //for (int w : comm)
    {
    //    //cout << comm.size() << endl;
        int w = *iter;    //w为点x的一个邻居
    //    //if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())    //找到一个三角形
    //for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    //{
        // int w = G.neighbor[x][i];
        //if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())   //找到一个三角形
        {
            //auto start = std::chrono::high_resolution_clock::now();
            int eid1 = G.edge[pair<int, int>(x, w)];
            int eid2 = G.edge[pair<int, int>(y, w)];
            //auto end = std::chrono::high_resolution_clock::now();
           // hash_time = hash_time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();


            //auto start4 = std::chrono::high_resolution_clock::now();
            bool inner_1 = false;    //标注其他两条边是否是内层边
            bool suv_1 = false;      //是否是生存的边
            int trussness_eid1 = hull_pair[eid1].first;
            //if (trussness_eid1 < trussness_eid) continue;
            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;
            //if (trussness_eid2 < trussness_eid) continue;
            int layer_eid2 = hull_pair[eid2].second;
            //auto end4= std::chrono::high_resolution_clock::now();
            //boo_time = boo_time + std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();

            //auto start2 = std::chrono::high_resolution_clock::now();
            if ((trussness_eid1 > trussness_eid) || (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) && Marks::discard[eid1] !=Marks::discard_mark)) inner_1 = true;
           
            if (suv.find(eid1) != suv.end()) suv_1 = true;
            //auto end2 = std::chrono::high_resolution_clock::now();
           // suv_time = suv_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();







            //auto start3 = std::chrono::high_resolution_clock::now();
            if ((trussness_eid2 > trussness_eid) || (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) && Marks::discard[eid2] != Marks::discard_mark)) inner_2 = true;
            
            if (suv.find(eid2) != suv.end()) suv_2 = true;
            //auto end3 = std::chrono::high_resolution_clock::now();
            //suv_time = suv_time + std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count();



            if ((inner_1 || suv_1) && (inner_2 || suv_2))             //两条边都满足，则support upperbound++
            {
                sup_upper++;
            }

        }
    }
    //auto end6 = std::chrono::high_resolution_clock::now();
    //for_time = for_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();
    

    return sup_upper;
}

//TriangleSet Tri;  //存放broken的三角形

inline void shrink_windows(Graph& G, int discard_edge, std::unordered_set<int>* suv, int* sup, vector<pair<int, int>>& hull_pair, int K, int anchor_edge, TriangleSet* Tri)  //递归方式调整存活的边的support。  //没有bug的版本
{

    pair<int, int> edge = G.edge2[discard_edge];   //获取边
    int x = edge.first;
    int y = edge.second;
    //if (G.neighbor[x].size() > G.neighbor[y].size()) {
        //int t = x;
        //x = y;
        //y = t;
   // }
   // std::unordered_set<int> comm = G.common_neighbor[edge];
   // vector<bool> visit(G.n + 1, false);

    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)  // 遍历该边的所有公共邻居
    {
        int w = *iter;    //w为点x的一个邻居
    //for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    //{
        //int w = G.neighbor[x][i];
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
            //visit[w] == true;
             // if (discard[e1] == true&&(*proccessed)[e1]==false) continue;   //若边已经被discrd，则该三角形不用处理
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())    //找到一个三角形
        //if (G.neighbor_hash[y].find(w) != G.neighbor_hash[y].end())
        {
            //int fuck = 0;   //测试有没有情况执行了两次  


            int e1 = G.edge[pair<int, int>(x, w)];
            int e2 = G.edge[pair<int, int>(y, w)];

            // if (G.trussness[e1] < G.trussness[anchor_edge] || G.trussness[e2] < G.trussness[anchor_edge]) continue;

            //if((discard[e2] == true && (*proccessed)[e2] == true) || (discard[e1] == true && (*proccessed)[e1] == true)) continue;
           /* if ((discard[e1] == true || discard[e2] == true))
            {
                if (discard[e1] == true &&(*used_to_suv)[e1]==true&&((*proccessed)[e1] == true)&& visit[w] == true) continue;

                if (discard[e2] == true &&(*used_to_suv)[e2]==true&&((*proccessed)[e2] == true)&& visit[w] == true) continue;
            }*/
            //auto b = std::chrono::high_resolution_clock::now();
            if ((*Tri).exists(x, y, w) == true) continue;//存储访问过的三角形)
            //auto e = std::chrono::high_resolution_clock::now();
            //tri_time= tri_time + std::chrono::duration_cast<std::chrono::microseconds>(e - b).count();

            if (!((Marks::discard[e2] == Marks::discard_mark && Marks::proccessed[e2] !=Marks::proccessed_mark) || (Marks::discard[e1] == Marks::discard_mark && Marks::proccessed[e1] != Marks::proccessed_mark)))
            {
                //if(discard[e1]==false&& (*proccessed)[e1] == false&& discard[e2] == true && (*proccessed)[e2] == false)

                if (hull_pair[e1].first > hull_pair[e2].first)  //e1 是trussness小的那条边
                {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;       //交换值
                }



                if (hull_pair[e1].first == hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)   //三条边trussness都相同的情况
                {




                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second <= hull_pair[discard_edge].second)//其他两条边层数相同并且在discard edge 外层 或本层
                    {
                        if (hull_pair[e1].second < hull_pair[e2].second)    //若两条边layer有大有小，且e1是小的那个  //则只处理e1
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)  //两条边都suv的情况下，都处理
                            {
                                sup[e1]--;

                               ////auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout <<discard_edge<< "  discard   " << e1 <<"   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                                if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                                {
                                    sup[e2]--;
                                    //auto begin = std::chrono::high_resolution_clock::now();
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    //auto end = std::chrono::high_resolution_clock::now();
                                    //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                    if (sup[e2] < K - 1)
                                    {
                                        fuck++;
                                        Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                        Marks::discard[e2] = Marks::discard_mark;
                                        (*suv).erase(e2);
                                        //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                        shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);

                                    }
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second)    //若两条边layer有大有小，且e2是小的那个  //则只处理e2
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 <<"   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                                if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                                {
                                    sup[e1]--;
                                    //auto begin = std::chrono::high_resolution_clock::now();
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    //auto end = std::chrono::high_resolution_clock::now();
                                    //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                    if (sup[e1] < K - 1)
                                    {
                                        fuck++;
                                        Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                        Marks::discard[e1] = Marks::discard_mark;
                                        (*suv).erase(e1);
                                        //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                        shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                        //continue;
                                    }
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                }
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)//如果两条边层数相同
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                    // continue;
                                }

                            }
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);

                                }
                                continue;

                            }


                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e1] == Marks::used_to_suv_mark)//新情况
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);

                                }
                                continue;

                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e2] == Marks::used_to_suv_mark)//新情况
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);

                                }
                                continue;

                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，e1在discard或更外层，e2在更内层
                    {



                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //continue;
                            }

                        }

                        if ((*suv).find(e2) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && ((*suv).find(e1) != (*suv).end() || Marks::used_to_suv[e1] == Marks::used_to_suv_mark))
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);

                                }
                                continue; // linux上跑由于edge处理顺序不一致，不加这个会出错
                            }
                        }

                        if ((*suv).find(e2) == (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e2] == Marks::used_to_suv_mark && (*suv).find(e1) != (*suv).end())//新情况
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }
                        }


                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second && hull_pair[e1].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，一个在discard或更外层，一个在更内层
                    {


                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }

                        }

                        if ((*suv).find(e1) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && ((*suv).find(e2) != (*suv).end() || Marks::used_to_suv[e2] == Marks::used_to_suv_mark))
                        {
                            if ((*suv).find(e1) != (*suv).end())
                            {
                                sup[e1]--;
                                //auto begin = std::chrono::high_resolution_clock::now();
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                //auto end = std::chrono::high_resolution_clock::now();
                                //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                    //  continue;
                                }
                                continue; //new
                            }
                        }

                        if ((*suv).find(e1) == (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e1] == Marks::used_to_suv_mark && (*suv).find(e2) != (*suv).end())//新情况
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }
                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)   //都在内层
                    {
                        if ((*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }

                        }
                        if ((*suv).find(e2) != (*suv).end())
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                // cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //continue;
                            }
                            continue;//new

                        }

                    }  //??

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//新情况
                    {
                        if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && (*suv).find(e2) != (*suv).end())  //新情况
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //  continue;
                            }
                        }
                        if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && (*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }
                        }
                    }

                }

                if (hull_pair[e1].first < hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)  //有一条边trussness更大
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //  continue;
                            }

                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //  continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }

                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_windows(G, e2, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                // continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //  continue;
                            }

                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            //auto begin = std::chrono::high_resolution_clock::now();
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            //auto end = std::chrono::high_resolution_clock::now();
                            //tri_time = //tri_time + std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_windows(G, e1, suv,   sup, hull_pair, K, anchor_edge,    Tri);
                                //  continue;
                            }

                        }
                    }
                }
            }







        }


        //visit[w] = true;
    }

    Marks::proccessed[discard_edge] = Marks::proccessed_mark;

}


inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path(Graph& G, int& anchor_edge, std::unordered_map<int, TreeNode>& TCT, vector<int>& containing_e, vector<pair<int, int>>& hull_pair, int& max_layer, std::unordered_set<int>& reuseable_node)    //找某一条anchor edge的followers
{

    int current_size = 0;
    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;
    TriangleSet Tri;
    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类
    

    map<int, priority_queue<Edge>> classified_edges;   //第一个值为tree的id  第二个为对应layer层 的边集合

    //bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;
    auto start10 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        if(G.neighbor_hash[y].find(w)!= G.neighbor_hash[y].end())
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(containing_e[anchor_edge]) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[containing_e[anchor_edge]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[anchor_edge]].push(e1);  //将该边存入对应队列
                        classified_edges[containing_e[anchor_edge]].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(containing_e[anchor_edge]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[containing_e[anchor_edge]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[anchor_edge]].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(containing_e[e_1]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[containing_e[e_1]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_1]].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(containing_e[e_2]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[containing_e[e_2]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_2]].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(containing_e[e_1]) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[containing_e[e_1]] = buffer;
                    }
                    else
                    {
                        classified_edges[containing_e[e_1]].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    auto end10 = std::chrono::high_resolution_clock::now();
    classified_edges_time = classified_edges_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();
    //广度搜索每个树节点的path




    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {


        int treeid = iter->first;   //得到treeid
        if (reuseable_node.find(treeid) != reuseable_node.end()) continue;


        //TreeNode node;

           //node= TCT.find(treeid)->second;
          // a++;


        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        //int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
       // std::fill(discard, discard + G.m+1, false);
       // std::fill(visited, visited + G.m+1, false);
       // std::fill(s, s + 100, 0);



        Marks::visited[anchor_edge] = Marks::visited_mark;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search


        int K;

        //priority_queue<Edge> Q;
        K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[treeid].size() != 0)
        {

            int e = classified_edges[treeid].top().id;
            classified_edges[treeid].pop();
			current_size++;


            // cout << e << endl;
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            int sup = get_support_upper_bound(G, e, hull_pair, suv);
           // auto end_SLA = std::chrono::high_resolution_clock::now();
            //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {

                // auto start_SLA = std::chrono::high_resolution_clock::now();
                if (Marks::visited[e] != Marks::visited_mark)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合
                    //计算strong triangle
                    Marks::s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;

                    for (auto ite = G.common_neighbor[pair<int,int>(u,v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                    //for (int i = 0; i < G.neighbor[u].size(); i++)   //将包含anchor的三角形的边按树结构分类
                    //{
                        //int w = G.neighbor[u][i];
                        //if (G.edge.find(pair<int, int>(v, w)) != G.edge.end())   //找到一个三角形
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())
                        {
                            int e_1 = G.edge[pair<int, int>(u, w)];
                            int e_2 = G.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && Marks::discard[e_2] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[treeid].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }


                    Marks::visited[e] = Marks::visited_mark;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();





            }

            else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            {

                Marks::discard[e] = Marks::discard_mark;   //不满足supportcheck的边将被丢弃
                Marks::s[e] = -1;  //设置为丢弃
                // cout << e << endl;
                 //vector<bool> proccessed(G.m, false);

                //vector<bool> used_to_suv(G.m + 1, false);
                //vector<bool> proccessed(G.m + 1, false);
                //memset(used_to_suv, false, sizeof(used_to_suv));
                //memset(proccessed, false, sizeof(proccessed));

                // cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                //auto start = std::chrono::high_resolution_clock::now();
                shrink_windows(G, e, &suv, Marks::s, hull_pair, K, anchor_edge, &Tri);
                //auto end = std::chrono::high_resolution_clock::now();
                //shrink_time = shrink_time + std::chrono::duration_cast<std::chrono::microseconds>(end- start).count();


                Tri.clear();
                Marks::proccessed_mark++;
                Marks::used_to_suv_mark++;
                //更新因为discard边而受到影响的support.

            }





        }





        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[treeid].push_back(*it);
            // cout << "follower:" << k << endl;
        }



        suv.clear();
        Marks::discard_mark++;
        //munmap(discard, size * sizeof(bool));
        Marks::visited_mark++;
        //munmap(visited, size * sizeof(bool));
        //munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;



    }
    Marks::ifexist_mark++;
    //munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;

    if (current_size < minmal_route_size) //统计路径的长度
        minmal_route_size = current_size;

    if (current_size > maximal_route_size)
        maximal_route_size = current_size;

    sum_size = sum_size + current_size;
    return res;
}





void Update_trussness(Graph* G, int anchor_edge, std::unordered_map<int, vector<int>> followers)//更新anchor一条边后的followers
{
    (*G).Truss_Table[(*G).trussness[anchor_edge]].erase(remove((*G).Truss_Table[(*G).trussness[anchor_edge]].begin(), (*G).Truss_Table[(*G).trussness[anchor_edge]].end(), anchor_edge), (*G).Truss_Table[(*G).trussness[anchor_edge]].end());
    (*G).trussness[anchor_edge] = INF;   //将anchor edge的trussness值设为无穷大
    (*G).sup[anchor_edge] = INF;   //将anchor边的支持度设置为无穷大


    for (auto iter = followers.begin(); iter != followers.end(); iter++)  //更新trussness，trussness table
    {
        for (int i = 0; i < iter->second.size(); i++)
        {
            int trussness = (*G).trussness[iter->second[i]];
            //更新trussTable
            (*G).Truss_Table[trussness].erase(remove((*G).Truss_Table[trussness].begin(), (*G).Truss_Table[trussness].end(), iter->second[i]), (*G).Truss_Table[trussness].end());
            (*G).Truss_Table[trussness + 1].push_back(iter->second[i]);


            (*G).trussness[iter->second[i]]++;     //更新followers的trussness
            if ((*G).trussness[iter->second[i]] > (*G).maxTrussness)
            {
                (*G).maxTrussness = (*G).trussness[iter->second[i]];
            }
        }
    }

}

void Update_trussness_update(Graph* G, int anchor_edge, const unordered_map<int, vector<int>>& followers)
{
    auto& tr = G->trussness;
    auto& sup = G->sup;
    auto& Table = G->Truss_Table;

    // 删除 anchor_edge
    {
        int old = tr[anchor_edge];
        auto& vec = Table[old];
        for (int i = 0; i < vec.size(); i++) {
            if (vec[i] == anchor_edge) {
                vec[i] = vec.back();
                vec.pop_back();
                break;
            }
        }
    }

    tr[anchor_edge] = INF;
    sup[anchor_edge] = INF;

    // followers 更新
    for (auto& kv : followers)
    {
        for (int eid : kv.second)
        {
            int old = tr[eid];

            // 从旧的 truss 层删除（O(1)）
            {
                auto& vec = Table[old];
                for (int i = 0; i < vec.size(); i++) {
                    if (vec[i] == eid) {
                        vec[i] = vec.back();
                        vec.pop_back();
                        break;
                    }
                }
            }

            // 增加到 tr+1 层（push_back O(1)）
            tr[eid] = old + 1;
            Table[old + 1].push_back(eid);

            if (tr[eid] > G->maxTrussness)
                G->maxTrussness = tr[eid];
        }
    }
}

struct edge_with_upperbound   //带有upper bound信息的边,用于排序
{
    int eid;
    int upper_bound;
};

bool cmp(edge_with_upperbound x, edge_with_upperbound y) {
    if(x.upper_bound == y.upper_bound)
        return x.eid > y.eid;
    else
        return x.upper_bound > y.upper_bound;
   
        
}

vector<edge_with_upperbound> get_follower_upper_bound(Graph& G, std::unordered_map<int, TreeNode>* Tree, vector<pair<vector<int>, vector<int>>>& SLA_PLA, vector<std::unordered_map<int, vector<int>>>& collected_followers, vector<std::unordered_set<int>>& reuseable_node, vector<bool>& ifcomputed)   //获取一条边的followers数量的上界值
{
    //auto sb = 0;
    vector<edge_with_upperbound> edges(G.m);
    
    for (int i = 0; i < SLA_PLA.size(); i++)
    {
        int sum = 0;

       
        for (int j = 0; j < SLA_PLA[i].first.size(); j++)
        {
            //auto aaaa = std::chrono::high_resolution_clock::now();
            if (reuseable_node[i].find(SLA_PLA[i].first[j]) != reuseable_node[i].end() && ifcomputed[i] == true)   //若发现某个节点的follower可以reuse，则将具体的follower数量代替upper bound，更精确,并且该边的followers被计算过了
            {
                if (collected_followers[i].find(SLA_PLA[i].first[j]) != collected_followers[i].end())
                    sum = sum + collected_followers[i].find(SLA_PLA[i].first[j])->second.size();
            }
            else
            {
                sum = sum + (*Tree).find(SLA_PLA[i].first[j])->second.edges.size();
            }
            //auto aaa = std::chrono::high_resolution_clock::now();
            //sb = sb + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
            //cout << "time:  " << std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count() << endl;

        }
       
        edges[i].eid = i;
        edges[i].upper_bound = sum;
       
    }
    


    //auto aaaa = std::chrono::high_resolution_clock::now();
    sort(edges.begin(), edges.end(), cmp);
    
    //auto aaa = std::chrono::high_resolution_clock::now();
    //sb = sb + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
   // cout << "time:  " << sb<< endl;
    return edges;
}

//void get_newlayers(Graph*G, vector<pair<int, int>>& edge, vector<pair<int, int>>*hull_pair,int *max)
//{
//    auto neighbor = (std::unordered_set<int>**) mmap(
//        nullptr,
//        ((*G).n + 1) * sizeof(std::unordered_set<int>*),
//        PROT_READ | PROT_WRITE,
//        MAP_ANONYMOUS | MAP_PRIVATE,
//        -1,
//        0
//    );
//    //初始化邻居
//
//    for (int i = 0; i < edge.size(); i++)
//    {
//        if (neighbor[edge[i].first] == nullptr)  //若指针指向空，则表示该处邻居节点没有初始化，则初始化后再添加
//        {
//            neighbor[edge[i].first] = new std::unordered_set<int>();
//            //neighbor[edge[i].first]= new (&GLOBAL_POOL) std::pmr::unordered_set<int>(&GLOBAL_POOL);
//            neighbor[edge[i].first]->insert(edge[i].second);
//        }
//        else
//        {
//            neighbor[edge[i].first]->insert(edge[i].second);
//        }
//
//        if (neighbor[edge[i].second] == nullptr)  //同理
//        {
//            neighbor[edge[i].second] = new std::unordered_set<int>();
//            //neighbor[edge[i].second] = new (&GLOBAL_POOL) std::pmr::unordered_set<int>(&GLOBAL_POOL);
//            neighbor[edge[i].second]->insert(edge[i].first);
//        }
//        else
//        {
//            neighbor[edge[i].second]->insert(edge[i].first);
//        }
//    }
//    //算支持度
//    vector<int> sup((*G).m + 10, 0);
//
//    for (int i = 0; i < edge.size(); i++) {
//        int eid = (*G).edge[edge[i]];
//        int u = edge[i].first;
//        int v = edge[i].second;
//        
//        // 遍历 u 的邻居，找共同邻居
//        for (int w : *neighbor[u]) {
//            if (neighbor[v]->count(w)) {
//                // 找到一个三角形 (u,v,w)
//                sup[eid]++;
//            }
//        }
//    }
//
//
//    //算layers
//    vector<vector<int>> truss_table((*G).maxTrussness + 10);
//    vector<bool> del((*G).m+10,false);
//    for (int i = 0; i < edge.size(); i++)
//    {
//        int eid = (*G).edge[edge[i]];
//        if ((*G).trussness[eid] < (*G).maxTrussness)//不是anchor edge
//            truss_table[(*G).trussness[eid]].push_back(eid);
//    }
//
//    for (int k = 3; k < truss_table.size(); k++)
//    {
//
//        std::unordered_set<int> K_hull;
//        K_hull.insert((*G).Truss_Table[k - 1].begin(), (*G).Truss_Table[k - 1].end());   //得到k-1 hull 的所有边的边标号
//
//        int layer = 1;      //记录层数
//        // auto start = std::chrono::high_resolution_clock::now();
//        while (K_hull.size() != 0)
//        {
//
//
//
//            queue<int> Q;
//
//
//            for (auto iter = K_hull.begin(); iter != K_hull.end(); iter++)
//            {
//
//                if (sup[*iter] < k - 2)
//                {
//                    (*hull_pair)[*iter].first = k - 1;
//                    (*hull_pair)[*iter].second = layer;
//                    Q.push(*iter);
//                }
//            }
//
//            //调整受影响的边支持度
//            while (Q.size() > 0)
//            {
//                int a = Q.front();
//                K_hull.erase(a);
//                del[a] = true;    //该边标记为删除
//
//                Q.pop();
//
//
//
//                int x = (*G).edge2[a].first;
//                int y = (*G).edge2[a].second;
//
//
//                // if (G.neighbor[x].size() > G.neighbor[y].size()) {
//                   //  int t = x;
//                    // x = y;
//                   //  y = t;
//                 //}
//                //std::vector<int> common_neighbors;
//                if (neighbor[x] && neighbor[y]) { // 两个节点都有邻居
//                    // 遍历较小的集合，提高效率
//                    std::unordered_set<int>* smaller = (neighbor[x]->size() < neighbor[y]->size()) ? neighbor[x] : neighbor[y];
//                    std::unordered_set<int>* larger = (smaller == neighbor[x]) ? neighbor[y] : neighbor[x];
//
//                  for (int w : *smaller) {
//                        
//                      if (larger->count(w)) {
//
//                          int e1 = (*G).edge[pair<int, int>(x, w)];
//                          if (del[e1] == true) continue;         //若一条边已被删除，则什么都不做
//
//                          //if (neighbor_hash[y].find(*iter) != neighbor_hash[y].end())    //找到公共点，一个三角形
//                          //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
//                          {
//                              int e2 = (*G).edge[pair<int, int>(y, w)];
//                              if (del[e2] == true) continue;      //边被删除，则表示该三角形已经不存在
//                              sup[e2]--;
//
//                              //e = G.edge[pair<int, int>(x, w)];
//                              sup[e1]--;
//
//                          }
//                      }
//
//                }
//
//                // neighbor_hash[x].erase(y);
//                // neighbor_hash[y].erase(x);
//
//            }
//
//
//            layer++;
//
//        }
//        // auto end = std::chrono::high_resolution_clock::now();
//        // time = time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
//         //cout << "time" << time << endl;
//        if (layer > (*max))
//        {
//            (*max) = layer;
//        }
//
//    }
//    
//    }
//   
//
//}

vector<std::unordered_set<int>> follower_reuse(int anchor_edge, Graph* G, std::unordered_map<int, TreeNode>* TCT, vector<pair<vector<int>, vector<int>>>* SLA_PLA, vector<unordered_map<int, vector<int>>>* LA, vector<int>* containing_e, std::unordered_map<int, vector<int>>& followers)   //根据选择的anchor edge更新树结构，并计算出不需要重新计算的followers
{
    vector<std::unordered_set<int>> res((*G).m);   //针对每个edge存放可以reuse的树节点
    

    for (int i = 0; i < (*G).m; i++)//初始化res
    {
        for (int j = 0; j < (*SLA_PLA)[i].first.size(); j++)
        {
            res[i].insert((*SLA_PLA)[i].first[j]);
        }

    }

    //把 sla(anchor_edge) 中的边的PLA 中的边与sla(anchor_edge)交集部分删除
    vector<int> E_ex;
    
    bool a = false; //标记sla（anchor）是否包含 containinge[anchor]
    for (int i = 0; i < (*SLA_PLA)[anchor_edge].first.size(); i++)   //搜集sla（ex）的所有边
    { 
        if ((*SLA_PLA)[anchor_edge].first[i] == (*containing_e)[anchor_edge]) { a = true; }
        TreeNode node = (*TCT).find((*SLA_PLA)[anchor_edge].first[i])->second;
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
    }

    if (a == false)
    {
        TreeNode node = (*TCT).find((*containing_e)[anchor_edge])->second;
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
    }
    

    for (int i = 0; i < E_ex.size(); i++)         // 把不能reuse的部分删除
    {
        int id = (*containing_e)[E_ex[i]];

        res[E_ex[i]].erase(id);

        for (auto iter = (*LA)[E_ex[i]].begin(); iter != (*LA)[E_ex[i]].end(); iter++)
        {
            for (int j = 0; j < iter->second.size(); j++)
            {
                res[iter->second[j]].erase(id);
            }
        }
    }
   

    Update_trussness(G, anchor_edge, followers);

    vector<pair<int, int>> edges;
    int rootid = (*TCT).find((*containing_e)[anchor_edge])->second.P;
    if (rootid != -1)  //若该节点不是根节点
    {
        (*TCT).find(rootid)->second.C.erase(remove((*TCT).find(rootid)->second.C.begin(), (*TCT).find(rootid)->second.C.end(), (*containing_e)[anchor_edge]), (*TCT).find(rootid)->second.C.end());   //删除child信息

    }

 
    queue<int> Q;    //广度搜集
    Q.push((*containing_e)[anchor_edge]);


    while (Q.size() != 0)
    {
        int id = Q.front();
        Q.pop();
        TreeNode node = (*TCT).find(id)->second;
        edges.insert(edges.end(), node.edges.begin(), node.edges.end());
        for (int i = 0; i < node.C.size(); i++)
        {
 
            Q.push(node.C[i]);
        }

        (*TCT).erase(id);
    }





    tree((*G), edges, rootid, TCT);   


    
    //重新计算SLA_PLA
    
    

    (*containing_e) = Get_treenode_containing_e(*TCT, *G);

    
   
    (*SLA_PLA) = GET_SLA_PLA(*containing_e, *G);
    
    

    (*LA) = Get_LA(*G, *containing_e);
    
  

    vector<int> E_ex_buffer;
    vector<bool> if_insert((*G).m, false); 

    for (int i = 0; i < E_ex.size(); i++)
    {
        if (E_ex[i] != anchor_edge && if_insert[(*containing_e)[E_ex[i]]] == false)
        {
            TreeNode node = (*TCT).find((*containing_e)[E_ex[i]])->second;
            E_ex_buffer.insert(E_ex_buffer.end(), node.E.begin(), node.E.end());
            if_insert[(*containing_e)[E_ex[i]]] = true;
        }

    }

    for (int i = 0; i < E_ex_buffer.size(); i++)         
    {
        if (find(E_ex.begin(), E_ex.end(), E_ex_buffer[i]) != E_ex.end()) continue;

        int id = (*containing_e)[E_ex_buffer[i]];

        res[E_ex_buffer[i]].erase(id);

        for (auto iter = (*LA)[E_ex_buffer[i]].begin(); iter != (*LA)[E_ex_buffer[i]].end(); iter++)
        {
            for (int j = 0; j < iter->second.size(); j++)
            {
                res[iter->second[j]].erase(id);
            }
        }
    }
   
    return res;
}

//vector<std::unordered_set<int>> follower_reuse_update(int anchor_edge, Graph* G, std::unordered_map<int, TreeNode>* TCT, vector<pair<vector<int>, vector<int>>>* SLA_PLA, vector<int>* containing_e, std::unordered_map<int, vector<int>>& followers,vector<pair<int,int>> *hull_pair,int *max)   //根据选择的anchor edge更新树结构，并计算出不需要重新计算的followers
//{
//
//   
//    vector<std::unordered_set<int>> res((*G).m);   //针对每个edge存放可以reuse的树节点
//
//
//    for (int i = 0; i < (*G).m; i++)//初始化res
//    {
//        for (int j = 0; j < (*SLA_PLA)[i].first.size(); j++)
//        {
//            res[i].insert((*SLA_PLA)[i].first[j]);
//        }
//
//    }
//
//    unordered_set<int> un_reauseable_id; //存储所有不能reuse的node id
//    //把 sla(anchor_edge) 中的边的PLA 中的边与sla(anchor_edge)交集部分删除
//    vector<int> E_ex;
//
//    bool a = false; //标记sla（anchor）是否包含 containinge[anchor]
//    for (int i = 0; i < (*SLA_PLA)[anchor_edge].first.size(); i++)   //搜集sla（ex）的所有边
//    {
//        if ((*SLA_PLA)[anchor_edge].first[i] == (*containing_e)[anchor_edge]) { a = true; }
//        TreeNode node = (*TCT).find((*SLA_PLA)[anchor_edge].first[i])->second;
//        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
//        if (un_reauseable_id.find(node.id) == un_reauseable_id.end())
//        {
//            un_reauseable_id.insert(node.id);
//        }
//        
//    }
//
//    if (a == false)
//    {
//        TreeNode node = (*TCT).find((*containing_e)[anchor_edge])->second;
//        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
//        un_reauseable_id.insert(node.id);
//    }
//
//
//    for (auto iter = un_reauseable_id.begin(); iter != un_reauseable_id.end(); iter++)
//    {
//        for (int i = 0; i < (*G).m; i++)
//        {
//            res[i].erase(*iter);
//        }
//    }
//
//    //auto aaa = std::chrono::high_resolution_clock::now();
//    //t=t+ std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
//    //for (int i = 0; i < E_ex.size(); i++)         // 把不能reuse的部分删除
//    //{
//    //    int id = (*containing_e)[E_ex[i]];
//
//    //    res[E_ex[i]].erase(id);
//
//    //    for (auto iter = (*LA)[E_ex[i]].begin(); iter != (*LA)[E_ex[i]].end(); iter++)
//    //    {
//    //        for (int j = 0; j < iter->second.size(); j++)
//    //        {
//    //            res[iter->second[j]].erase(id);
//    //        }
//    //    }
//    //}
//
//
//    Update_trussness(G, anchor_edge, followers);
//    //更新trussness 和layer,重构子树
//
//    //auto aaaa = std::chrono::high_resolution_clock::now();
//    //搜集以anchor edge所在树节点为根的子树的边
//    vector<pair<int, int>> edges;
//    int rootid = (*TCT).find((*containing_e)[anchor_edge])->second.P;
//    if (rootid != -1)  //若该节点不是根节点
//    {
//        (*TCT).find(rootid)->second.C.erase(remove((*TCT).find(rootid)->second.C.begin(), (*TCT).find(rootid)->second.C.end(), (*containing_e)[anchor_edge]), (*TCT).find(rootid)->second.C.end());   //删除child信息
//    }
//
//    //std::unordered_map<int, TreeNode> tree_buffer;  //存储原先的树节点;
//    queue<int> Q;    //广度搜集
//    Q.push((*containing_e)[anchor_edge]);
//
//
//    while (Q.size() != 0)
//    {
//        int id = Q.front();
//        Q.pop();
//        TreeNode node = (*TCT).find(id)->second;
//        edges.insert(edges.end(), node.edges.begin(), node.edges.end());
//        for (int i = 0; i < node.C.size(); i++)
//        {
//            //cout << node.C[i]<<"  ";
//            Q.push(node.C[i]);
//        }
//        //cout << endl;
//       // tree_buffer[id] = node;
//        (*TCT).erase(id);
//    }
//    //树里面follower的合并会导致id发生变化，如果变了，那不用管。
//
//    tree_update((*G), edges, rootid, TCT);   //重构子树
//
//    get_newlayers(G,edges,hull_pair,max);
//    cout << "tree finish!" << endl;
//    //auto aaa = std::chrono::high_resolution_clock::now();
//    //t=t+ std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
//    //auto aaaa = std::chrono::high_resolution_clock::now();
//
//    //重新计算SLA_PLA  和LA  containing_e
//
//
//    //cout << "fuck" << endl;
//    (*containing_e) = Get_treenode_containing_e(*TCT, *G);
//    //cout << "shit" << endl;
//
//
//    (*SLA_PLA) = GET_SLA_PLA(*containing_e, *G);
//
//
//    //cout << "cnm" << endl;
//    //(*LA) = Get_LA(*G, *containing_e);
//
//    //auto aaa = std::chrono::high_resolution_clock::now();
//    //t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
//
//
//    //aaaa = std::chrono::high_resolution_clock::now();
//
//    vector<int> E_ex_buffer;
//    vector<bool> if_insert((*G).m, false); //防止数据重复插入
//
//    for (int i = 0; i < E_ex.size(); i++)
//    {
//        if (E_ex[i] != anchor_edge && if_insert[(*containing_e)[E_ex[i]]] == false)
//        {
//            TreeNode node = (*TCT).find((*containing_e)[E_ex[i]])->second;
//            E_ex_buffer.insert(E_ex_buffer.end(), node.E.begin(), node.E.end());
//            if_insert[(*containing_e)[E_ex[i]]] = true;
//            if (un_reauseable_id.find(node.id) == un_reauseable_id.end())
//            {
//                un_reauseable_id.insert(node.id);
//            }
//        }
//
//    }
//
//
//    for (auto iter = un_reauseable_id.begin(); iter != un_reauseable_id.end(); iter++)
//    {
//        for (int i = 0; i < (*G).m; i++)
//        {
//            res[i].erase(*iter);
//        }
//    }
//
//    //aaa = std::chrono::high_resolution_clock::now();
//    //t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
//    //for (int i = 0; i < E_ex_buffer.size(); i++)         // 把不能reuse的部分删除
//    //{
//    //    if (find(E_ex.begin(), E_ex.end(), E_ex_buffer[i]) != E_ex.end()) continue;
//
//    //    int id = (*containing_e)[E_ex_buffer[i]];
//
//    //    res[E_ex_buffer[i]].erase(id);
//
//    //    for (auto iter = (*LA)[E_ex_buffer[i]].begin(); iter != (*LA)[E_ex_buffer[i]].end(); iter++)
//    //    {
//    //        for (int j = 0; j < iter->second.size(); j++)
//    //        {
//    //            res[iter->second[j]].erase(id);
//    //        }
//    //    }
//    //}
//    cout << "reuse finish!" << endl;
//    return res;
//}

long long tree_time = 0;
long long expire = 0;
long long expire_edges = 0;

vector<std::unordered_set<int>> follower_reuse_update(int anchor_edge, Graph* G, std::unordered_map<int, TreeNode>* TCT, vector<pair<vector<int>, vector<int>>>* SLA_PLA, vector<int>* containing_e, std::unordered_map<int, vector<int>>& followers)   //根据选择的anchor edge更新树结构，并计算出不需要重新计算的followers
{


    vector<std::unordered_set<int>> res((*G).m);   //针对每个edge存放可以reuse的树节点


    for (int i = 0; i < (*G).m; i++)//初始化res
    {
        for (int j = 0; j < (*SLA_PLA)[i].first.size(); j++)
        {
            res[i].insert((*SLA_PLA)[i].first[j]);
        }

    }

    unordered_set<int> un_reauseable_id; //存储所有不能reuse的node id
    //把 sla(anchor_edge) 中的边的PLA 中的边与sla(anchor_edge)交集部分删除
    vector<int> E_ex;

    bool a = false; //标记sla（anchor）是否包含 containinge[anchor]
    for (int i = 0; i < (*SLA_PLA)[anchor_edge].first.size(); i++)   //搜集sla（ex）的所有边
    {
        if ((*SLA_PLA)[anchor_edge].first[i] == (*containing_e)[anchor_edge]) { a = true; }
        TreeNode node = (*TCT).find((*SLA_PLA)[anchor_edge].first[i])->second;
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
        if (un_reauseable_id.find(node.id) == un_reauseable_id.end())
        {
            un_reauseable_id.insert(node.id);
        }

    }

    if (a == false)
    {
        TreeNode node = (*TCT).find((*containing_e)[anchor_edge])->second;
        E_ex.insert(E_ex.end(), node.E.begin(), node.E.end());
        un_reauseable_id.insert(node.id);
    }


    for (auto iter = un_reauseable_id.begin(); iter != un_reauseable_id.end(); iter++)
    {
        for (int i = 0; i < (*G).m; i++)
        {
            res[i].erase(*iter);
        }
    }

    //auto aaa = std::chrono::high_resolution_clock::now();
    //t=t+ std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
    //for (int i = 0; i < E_ex.size(); i++)         // 把不能reuse的部分删除
    //{
    //    int id = (*containing_e)[E_ex[i]];

    //    res[E_ex[i]].erase(id);

    //    for (auto iter = (*LA)[E_ex[i]].begin(); iter != (*LA)[E_ex[i]].end(); iter++)
    //    {
    //        for (int j = 0; j < iter->second.size(); j++)
    //        {
    //            res[iter->second[j]].erase(id);
    //        }
    //    }
    //}


    Update_trussness(G, anchor_edge, followers);
    //更新trussness 和layer,重构子树

    auto aaaa = std::chrono::high_resolution_clock::now();
    //搜集以anchor edge所在树节点为根的子树的边
    vector<pair<int, int>> edges;
    int rootid = (*TCT).find((*containing_e)[anchor_edge])->second.P;
    if (rootid != -1)  //若该节点不是根节点
    {
        (*TCT).find(rootid)->second.C.erase(remove((*TCT).find(rootid)->second.C.begin(), (*TCT).find(rootid)->second.C.end(), (*containing_e)[anchor_edge]), (*TCT).find(rootid)->second.C.end());   //删除child信息
    }

    //std::unordered_map<int, TreeNode> tree_buffer;  //存储原先的树节点;
    queue<int> Q;    //广度搜集
    Q.push((*containing_e)[anchor_edge]);


    while (Q.size() != 0)
    {
        int id = Q.front();
        Q.pop();
        TreeNode node = (*TCT).find(id)->second;
        edges.insert(edges.end(), node.edges.begin(), node.edges.end());
        for (int i = 0; i < node.C.size(); i++)
        {
            //cout << node.C[i]<<"  ";
            Q.push(node.C[i]);
        }
        //cout << endl;
       // tree_buffer[id] = node;
        (*TCT).erase(id);
    }
    //树里面follower的合并会导致id发生变化，如果变了，那不用管。

    tree_update((*G), edges, rootid, TCT);   //重构子树

    //get_newlayers(G, edges, hull_pair, max);
    cout << "tree finish!" << endl;
    auto aaa = std::chrono::high_resolution_clock::now();
    tree_time = tree_time + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
    //auto aaaa = std::chrono::high_resolution_clock::now();

    //重新计算SLA_PLA  和LA  containing_e


    //cout << "fuck" << endl;
    (*containing_e) = Get_treenode_containing_e(*TCT, *G);
    //cout << "shit" << endl;


    (*SLA_PLA) = GET_SLA_PLA(*containing_e, *G);


    //cout << "cnm" << endl;
    //(*LA) = Get_LA(*G, *containing_e);

    //auto aaa = std::chrono::high_resolution_clock::now();
    //t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();


    //aaaa = std::chrono::high_resolution_clock::now();

    vector<int> E_ex_buffer;
    vector<bool> if_insert((*G).m, false); //防止数据重复插入

    for (int i = 0; i < E_ex.size(); i++)
    {
        if (E_ex[i] != anchor_edge && if_insert[(*containing_e)[E_ex[i]]] == false)
        {
            TreeNode node = (*TCT).find((*containing_e)[E_ex[i]])->second;
            E_ex_buffer.insert(E_ex_buffer.end(), node.E.begin(), node.E.end());
            if_insert[(*containing_e)[E_ex[i]]] = true;
            if (un_reauseable_id.find(node.id) == un_reauseable_id.end())
            {
                un_reauseable_id.insert(node.id);
            }
        }

    }

    
    for (auto iter = un_reauseable_id.begin(); iter != un_reauseable_id.end(); iter++)
    {
        for (int i = 0; i < (*G).m; i++)
        {
            res[i].erase(*iter);
        }
    }
    //统计要重算的边数量
    /*for (auto iter = un_reauseable_id.begin(); iter != un_reauseable_id.end(); iter++)
    {
        if ((*TCT).find(*iter) != (*TCT).end())
            expire++;
    }

    for (auto& pr : (*SLA_PLA)) {
        for (int x : pr.first) {
            if (un_reauseable_id.find(x) != un_reauseable_id.end())
            {
                expire_edges++;
                continue;
            }
               
            
        }
    }*/
    //aaa = std::chrono::high_resolution_clock::now();
    //t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
    //for (int i = 0; i < E_ex_buffer.size(); i++)         // 把不能reuse的部分删除
    //{
    //    if (find(E_ex.begin(), E_ex.end(), E_ex_buffer[i]) != E_ex.end()) continue;

    //    int id = (*containing_e)[E_ex_buffer[i]];

    //    res[E_ex_buffer[i]].erase(id);

    //    for (auto iter = (*LA)[E_ex_buffer[i]].begin(); iter != (*LA)[E_ex_buffer[i]].end(); iter++)
    //    {
    //        for (int j = 0; j < iter->second.size(); j++)
    //        {
    //            res[iter->second[j]].erase(id);
    //        }
    //    }
    //}
    cout << "reuse finish!" << endl;
    return res;
}

vector<int> greedy_path(Graph& G, int b)  //没有 upper bound和reuse
{
    auto s = std::chrono::high_resolution_clock::now();
    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    vector<bool> ifanchored(G.m, false);
    int max_layer = 0;
    vector<std::unordered_set<int>> reuseable_node(G.m);
    int trussness_gain = 0;
    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);

    //WriteTreeToFile(Tree, "tree.txt");

    std::unordered_map<int, TreeNode> Tree;// = ReadTreeFromFile("Tree.txt");

    tree(G, G.edge2, -1, &Tree);

    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);

    vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);
    int sb = 0;

    while (b > 0)
    {
        int max = 0;
        int select = -1;
        Marks::init(G.m);
        std::unordered_map<int, vector<int>> selected_followers;


        for (int i = 0; i < G.m; i++)
        {
            //cout << i << endl;

           

            std::unordered_map<int, vector<int>> followers = Get_Followers_With_Triangle_Path(G, i, Tree, containing_e, hull_pair, max_layer, reuseable_node[i]);

            int follower_number = 0;
           
           
            for (auto iter = followers.begin(); iter != followers.end(); iter++)  //处理followers
            {
                follower_number = follower_number + iter->second.size();
            }
            
            if (follower_number > max)
            {
                max = follower_number;
                select = i;
                selected_followers = followers;
            }

            if (i % 200000 == 0) cout << i << " " << std::flush;
            if (i % 1000000 == 0) cout << endl;
        }
        b--;
        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - s).count() << endl;
        if (b == 0) break;

        ifanchored[select] = true;

        follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);


       


        hull_pair = get_hull_pair(G, &max_layer);


        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }
    }

    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    cout << "maximal_route_size" << maximal_route_size << endl;
    cout << "minmal_route_size" << minmal_route_size << endl;
    cout << "sum_size" << sum_size << endl;
    return res;

}

vector<int> GAS_without_upperbound(Graph& G, int b)   //BL+T+P+R   //没有upper bound
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算

    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode
    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);


    std::unordered_map<int, TreeNode> Tree;


    tree(G, G.edge2, -1, &Tree);


    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);
    //vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);

    int sb = 0;
    auto end = std::chrono::high_resolution_clock::now();




    while (b > 0)
    {


        // cout << b << endl;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;


        //计算每条边的follower upper bound，并按从大到小的顺序处理。


        //vector<edge_with_upperbound> follower_upper_bound_ordered_edge = get_follower_upper_bound(G, &Tree, SLA_PLA, collected_followers, reuseable_node, ifcomputed);




        for (int i = 0; i < G.m; i++)
        {
            if (ifanchored[i] == true) continue;
            //cout << i << endl;
            //若发现结果全都可以reuse，则不再计算
            if (ifcomputed[i] == true)
            {
                if (number[i] > max)
                {
                    selected_followers = collected_followers[i];
                    max = number[i];
                    select = i;
                }
                continue;
            }

            //if (follower_upper_bound_ordered_edge[i].upper_bound < max)
               // break;
            //只计算不能reuse的tree node
            std::unordered_map<int, vector<int>> followers;
            followers = Get_Followers_With_Triangle_Path(G, i, Tree, containing_e, hull_pair, max_layer, reuseable_node[i]);


            int follower_number = 0;

            follower_number = number[i];
            for (auto iter = followers.begin(); iter != followers.end(); ++iter)  //处理followers
            {
                collected_followers[i][iter->first] = iter->second;
                follower_number = follower_number + iter->second.size();
            }
            number[i] = follower_number;
            ifcomputed[i] = true;



            if (follower_number > max)
            {
                selected_followers = collected_followers[i];
                max = follower_number;
                select = i;
                //cout << max;
            }

            if (i % 200000 == 0) cout << i << " " << std::flush;
            if (i % 1000000 == 0) cout << endl;

        }
        cout << endl;

        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;



        reuseable_node = follower_reuse_update(select, &G, &Tree, &SLA_PLA, &containing_e, selected_followers);
        //reuseable_node = follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);



        hull_pair = get_hull_pair(G, &max_layer);




        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }


        // 调整树结构以及相关数据结构
        for (int i = 0; i < G.m; i++)
        {
            vector<int> del;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {
                if (Tree.find(iter->first) == Tree.end() || reuseable_node[i].find(iter->first) == reuseable_node[i].end())
                {
                    del.push_back(iter->first);
                }
            }


            for (int j = 0; j < del.size(); j++)
            {
                number[i] = number[i] - collected_followers[i][del[j]].size();
                collected_followers[i].erase(del[j]);
            }
        }



        for (int i = 0; i < G.m; i++)//将不能reuse的部分 ifproccess设置为false，重新计算
        {
            if (ifcomputed[i] == false)
            {
                reuseable_node[i].clear();
                collected_followers[i].clear();
                number[i] = 0;
            }
            int j;
            bool ifreuse = true;
            for (j = 0; j < SLA_PLA[i].first.size(); j++)
            {
                
                if (reuseable_node[i].find(SLA_PLA[i].first[j]) == reuseable_node[i].end())
                {
                    number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                    collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    ifreuse = false;
                }
            }

            //for (auto it = reuseable_node[i].begin(); it!= reuseable_node[i].end(); it++)
            //{
                //if (find(SLA_PLA[i].first.begin(), SLA_PLA[i].first.end(), *it) == SLA_PLA[i].first.end())
                //{
                   // number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                   // collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    //ifreuse = false;
               // }
           // }

            if (ifreuse == false)
            {
                ifcomputed[i] = false;
            }
        }



    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    //cout << fuck << endl;
    return res;
}


vector<int> greedy_path_3(Graph& G, int b)   //BL+T+U+P
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);


    std::unordered_map<int, TreeNode> Tree;


    tree(G, G.edge2, -1, &Tree);


    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);
    vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);

    //int sb = 0;
    auto end = std::chrono::high_resolution_clock::now();




    while (b > 0)
    {


        // cout << b << endl;
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;


        //计算每条边的follower upper bound，并按从大到小的顺序处理。


        vector<edge_with_upperbound> follower_upper_bound_ordered_edge = get_follower_upper_bound(G, &Tree, SLA_PLA, collected_followers, reuseable_node, ifcomputed);
        cout << "upper bound finished!" << endl;



        for (int i = 0; i < follower_upper_bound_ordered_edge.size(); i++)
        {
            if (ifanchored[follower_upper_bound_ordered_edge[i].eid] == true) continue;
           

            if (follower_upper_bound_ordered_edge[i].upper_bound < max)
            {
                avoid = avoid + G.m - i;
                break;
            }

            std::unordered_map<int, vector<int>> followers;
            followers = Get_Followers_With_Triangle_Path(G, follower_upper_bound_ordered_edge[i].eid, Tree, containing_e, hull_pair, max_layer, reuseable_node[follower_upper_bound_ordered_edge[i].eid]);


            int follower_number = 0;

            for (auto iter = followers.begin(); iter != followers.end(); iter++)  //处理followers
            {
                follower_number = follower_number + iter->second.size();
            }

            if (follower_number > max)
            {
                max = follower_number;
                select = follower_upper_bound_ordered_edge[i].eid;
                selected_followers = followers;
            }

            if (i % 200000 == 0) cout << i << " " << std::flush;
            if (i % 1000000 == 0) cout << endl;

        }


        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << "avoid recomputation times with upper bound" << avoid << endl;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;




        follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);



        hull_pair = get_hull_pair(G, &max_layer);




        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }






       



    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    //cout << fuck << endl;
    return res;
}

long long time1 = 0;

long long time2 = 0;

vector<int> GAS(Graph& G, int b)
//包含了tree，path，和candidate剪枝和upper bound的算法
{
    auto s = std::chrono::high_resolution_clock::now();
    long long t = 0;
    long long h = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    auto bbb = std::chrono::high_resolution_clock::now();
    hull_pair = get_hull_pair(G, &max_layer);
    auto eee = std::chrono::high_resolution_clock::now();
    cout << "hull_pair time:  " << std::chrono::duration_cast<std::chrono::microseconds>(eee - bbb).count() << endl;
    std::unordered_map<int, TreeNode> Tree;
    Marks::init(G.m + 10);
    auto bb = std::chrono::high_resolution_clock::now();
    tree_update(G, G.edge2, -1, &Tree);
    auto bbbb = std::chrono::high_resolution_clock::now();
    //cout << std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count() << endl;
    cout << "tree construction finished ,time:  "<< std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count()<< endl;
	cout << "tree size:" << Tree.size() << endl;
    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);
   //vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);
    cout << "comm_time=" << comm_time << endl;
    cout << "min_truss_time:" << min_truss_time << endl;
    cout << "neig_init_time" << neig_init_time << endl;
    cout << "edgecollect_time" << edgecollect_time << endl;
    cout << "ptr delete time:" << ptr_delete_time << endl;
    cout << "search time:" << search_time << endl;
    cout << "vis time:" << vis_time << endl;
    cout << "erase time:" << erase_time << endl;
    cout << "insert time" << insert_time << endl;

   
    //int sb = 0;
    //auto end = std::chrono::high_resolution_clock::now();

     

  
   
    while (b > 0)
    {
       

       // cout << b << endl;
        int max = 0;
        int select = -1;
        int avoid = 0;
        std::unordered_map<int, vector<int>> selected_followers;


        //计算每条边的follower upper bound，并按从大到小的顺序处理。
        //auto b3 = std::chrono::high_resolution_clock::now();
        Marks::init(G.m + 10);
        //uto e3 = std::chrono::high_resolution_clock::now();
        //cout << "mark time" << std::chrono::duration_cast<std::chrono::microseconds>(e3 - b3).count() << endl;

        //auto b2 = std::chrono::high_resolution_clock::now();
        vector<edge_with_upperbound> follower_upper_bound_ordered_edge = get_follower_upper_bound(G, &Tree, SLA_PLA, collected_followers, reuseable_node, ifcomputed);
        auto e2 = std::chrono::high_resolution_clock::now();
        //cout << "upperbound time" << std::chrono::duration_cast<std::chrono::microseconds>(e2 - b2).count() << endl;

        cout << "time before followers computation:" << std::chrono::duration_cast<std::chrono::microseconds>(e2 - start).count() << endl;
        //cout << "upper bound finished! construction time: " << std::chrono::duration_cast<std::chrono::microseconds>(aaa- aaaa).count() << endl;
        
        
        for (int i = 0; i < follower_upper_bound_ordered_edge.size(); i++)
        {

            //auto b4 = std::chrono::high_resolution_clock::now();
            if (ifanchored[follower_upper_bound_ordered_edge[i].eid] == true) continue;
            //cout << i << endl;
            //若发现可以reuse，则不再计算
            if (ifcomputed[follower_upper_bound_ordered_edge[i].eid] == true)
            {
                if (number[follower_upper_bound_ordered_edge[i].eid] > max)
                {
                    selected_followers = collected_followers[follower_upper_bound_ordered_edge[i].eid];
                    max = number[follower_upper_bound_ordered_edge[i].eid];
                    select = follower_upper_bound_ordered_edge[i].eid;
                }
                continue;
            }
           // auto e4 = std::chrono::high_resolution_clock::now();
            //time1 = time1 + std::chrono::duration_cast<std::chrono::microseconds>(e4 - b4).count();

            if (follower_upper_bound_ordered_edge[i].upper_bound < max)
            {
                avoid = avoid + G.m - i;
                break;
            }

            auto b= std::chrono::high_resolution_clock::now();
            std::unordered_map<int, vector<int>> followers;
            followers = Get_Followers_With_Triangle_Path(G, follower_upper_bound_ordered_edge[i].eid, Tree, containing_e, hull_pair, max_layer, reuseable_node[follower_upper_bound_ordered_edge[i].eid]);
            auto e = std::chrono::high_resolution_clock::now();
           // cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;
            followers_time = followers_time + std::chrono::duration_cast<std::chrono::microseconds>(e - b).count();
           

            //auto b5 = std::chrono::high_resolution_clock::now();
            int follower_number = 0;

            follower_number = number[follower_upper_bound_ordered_edge[i].eid];
            for (auto iter = followers.begin(); iter!=followers.end(); ++iter)  //处理followers
            {
                collected_followers[follower_upper_bound_ordered_edge[i].eid][iter->first] = iter->second;
                follower_number = follower_number + iter->second.size();
            }
            number[follower_upper_bound_ordered_edge[i].eid] = follower_number;
            ifcomputed[follower_upper_bound_ordered_edge[i].eid] = true;

            //auto e5 = std::chrono::high_resolution_clock::now();
            //time2 = time2 + std::chrono::duration_cast<std::chrono::microseconds>(e5 - b5).count();

            if (follower_number > max)
            {
                selected_followers = collected_followers[follower_upper_bound_ordered_edge[i].eid];
                max = follower_number;
                select = follower_upper_bound_ordered_edge[i].eid;
                //cout << max;
            }

            //输出本轮的计算进度
            if (i % 200000 == 0) cout << i << " "<<std::flush;
            if (i % 1000000 == 0) cout << endl;
        }


        cout << endl;
        
        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << "avoid recomputation times with upper bound" << avoid << endl;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for(auto iter= selected_followers.begin();iter!= selected_followers.end();iter++)
        followersres.insert(followersres.end(),iter->second.begin(),iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();
    
        cout << 100 - b <<"  "<<std::chrono::duration_cast<std::chrono::microseconds>(end - start).count()<<endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;

        
    
        auto aaaa = std::chrono::high_resolution_clock::now();
        Marks::init(G.m + 10);
        reuseable_node = follower_reuse_update(select, &G, &Tree, &SLA_PLA, &containing_e, selected_followers);
        //reuseable_node = follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);
        auto aaa = std::chrono::high_resolution_clock::now();
        t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
        /*int partical=0;
        int full = 0;
        int unreuse = 0;*/
        // 统计reuseable的点
        //for (int i = 0; i < G.m; i++)
        //{   
        //    int reuse=0;  //统计能reuse的node

        //    for (int j = 0; j < SLA_PLA[i].first.size(); j++)
        //    {

        //        if (reuseable_node[i].find(SLA_PLA[i].first[j]) != reuseable_node[i].end())
        //        {
        //            reuse++;
        //        }
        //    }

        //    if (reuse == SLA_PLA[i].first.size()) full++;
        //    if (reuse < SLA_PLA[i].first.size()&&reuse!=0) partical++;
        //    if (reuse == 0&& SLA_PLA[i].first.size()!=0) unreuse++;
        //}

        //cout << " full reuseable edges: " << full << endl;
        //cout << " partical reuseable edges: " << partical << endl;
        //cout << " unreuseable edges: " << unreuse << endl;
        aaaa = std::chrono::high_resolution_clock::now();
        hull_pair = get_hull_pair(G, &max_layer);
        aaa = std::chrono::high_resolution_clock::now();
        h=h+ std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
       


        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }

        
        // 调整树结构以及相关数据结构  把不能reuse的result删掉
        for (int i = 0; i < G.m; i++)
        {
            vector<int> del;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {
                //若树的id变了，或者不能reuse，则从结果集中删除
                if (Tree.find(iter->first) == Tree.end() || reuseable_node[i].find(iter->first) == reuseable_node[i].end())
                {
                    del.push_back(iter->first);
                }
            }


            for (int j = 0; j < del.size(); j++)
            {
                number[i] = number[i] - collected_followers[i][del[j]].size();
                collected_followers[i].erase(del[j]);
            }
        }


        
        for (int i = 0; i < G.m; i++)//将不能reuse的部分 ifproccess设置为false，重新计算
        {
            if (ifcomputed[i] == false)
            {
                reuseable_node[i].clear();
                collected_followers[i].clear();
                number[i] = 0;
            }
            int j;
            bool ifreuse = true;
            for (j = 0; j < SLA_PLA[i].first.size(); j++)
            {

                if (reuseable_node[i].find(SLA_PLA[i].first[j]) == reuseable_node[i].end())
                {
                    number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                    collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    ifreuse = false;
                }
            }

            //for (auto it = reuseable_node[i].begin(); it!= reuseable_node[i].end(); it++)
            //{
                //if (find(SLA_PLA[i].first.begin(), SLA_PLA[i].first.end(), *it) == SLA_PLA[i].first.end())
                //{
                   // number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                   // collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    //ifreuse = false;
               // }
           // }

            if (ifreuse == false)
            {
                ifcomputed[i] = false;
            }
        }

       
        
    }

    
   
    

    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }

    
    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;
    
    cout << gain << endl;

   // cout <<"total time" << fuck << endl;

    cout << " followers computation time:" << followers_time << endl;
    cout << "shrink_time:" << shrink_time << endl;
    //cout << "time: " << a << endl;
    cout << "tri time:" << tri_time << endl;
    cout << "tri search time:" << tri_search_time << endl;
    cout << "reuse time:" << t << endl;
    cout << "hull_pair_time: " << h << endl;
    cout << "tree reconstruct time:" << tree_time << endl;

    cout << "expired tree node" << expire << endl;
    cout << "expired edges" << expire_edges << endl;
    //cout << fuck << endl;
   // cout << "time1:" << time1 << endl;
    //cout << "time2" << time2 << endl;
    return res;
}

vector<int> GAS_para(Graph& G, int b, int thread_number)   //包含了tree，path，和candidate剪枝和upper bound的算法
{
    //long long expire_edges = 0;
    auto s = std::chrono::high_resolution_clock::now();
    long long t = 0;
    long long h = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    auto bbb = std::chrono::high_resolution_clock::now();
    hull_pair = get_hull_pair(G, &max_layer);
    auto eee = std::chrono::high_resolution_clock::now();
    cout << "hull_pair time:  " << std::chrono::duration_cast<std::chrono::microseconds>(eee - bbb).count() << endl;
    std::unordered_map<int, TreeNode> Tree;
    Marks::init(G.m + 10);
    auto bb = std::chrono::high_resolution_clock::now();
    tree_update(G, G.edge2, -1, &Tree);
    auto bbbb = std::chrono::high_resolution_clock::now();
    //cout << std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count() << endl;
    cout << "tree construction finished ,time:  " << std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count() << endl;
    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);
    //vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);
    cout << "comm_time=" << comm_time << endl;
    cout << "min_truss_time:" << min_truss_time << endl;
    cout << "neig_init_time" << neig_init_time << endl;
    cout << "edgecollect_time" << edgecollect_time << endl;
    cout << "ptr delete time:" << ptr_delete_time << endl;
    cout << "search time:" << search_time << endl;
    cout << "vis time:" << vis_time << endl;
    cout << "erase time:" << erase_time << endl;
    cout << "insert time" << insert_time << endl;


    //int sb = 0;
    //auto end = std::chrono::high_resolution_clock::now();





    while (b > 0)
    {


        // cout << b << endl;
        int max = 0;
        int select = -1;
        int avoid = 0;
        std::unordered_map<int, vector<int>> selected_followers;


        //计算每条边的follower upper bound，并按从大到小的顺序处理。
        //auto b3 = std::chrono::high_resolution_clock::now();
        //Marks::init(G.m + 10);
        //uto e3 = std::chrono::high_resolution_clock::now();
        //cout << "mark time" << std::chrono::duration_cast<std::chrono::microseconds>(e3 - b3).count() << endl;

        //auto b2 = std::chrono::high_resolution_clock::now();
        //vector<edge_with_upperbound> follower_upper_bound_ordered_edge = get_follower_upper_bound(G, &Tree, SLA_PLA, collected_followers, reuseable_node, ifcomputed);
        auto e2 = std::chrono::high_resolution_clock::now();
        //cout << "upperbound time" << std::chrono::duration_cast<std::chrono::microseconds>(e2 - b2).count() << endl;

        cout << "time before followers computation:" << std::chrono::duration_cast<std::chrono::microseconds>(e2 - start).count() << endl;
        //cout << "upper bound finished! construction time: " << std::chrono::duration_cast<std::chrono::microseconds>(aaa- aaaa).count() << endl;

#pragma omp parallel num_threads(thread_number)
        {
            static thread_local bool marks_inited = false;
            if (!marks_inited) {
                Marks::init(G.m + 10);
                marks_inited = true;
                a++;
            }
#pragma omp for schedule(dynamic) 
            for (int i = 0; i < G.m; i++)
            {


                
                //auto b4 = std::chrono::high_resolution_clock::now();
                //if (ifanchored[follower_upper_bound_ordered_edge[i].eid] == true) //continue;
                //cout << i << endl;
                //若发现可以reuse，则不再计算
                if (ifcomputed[i] == true)
                {
#pragma omp critical
                    {
                        if (number[i] > max)
                        {
                            selected_followers = collected_followers[i];
                            max = number[i];
                            select = i;
                        }
                    }

                    //continue;
                }
                // auto e4 = std::chrono::high_resolution_clock::now();
                 //time1 = time1 + std::chrono::duration_cast<std::chrono::microseconds>(e4 - b4).count();

                if (ifanchored[i] == false&& ifcomputed[i] == false)
                {
                    std::unordered_map<int, vector<int>> followers;
                    followers = Get_Followers_With_Triangle_Path(G, i, Tree, containing_e, hull_pair, max_layer, reuseable_node[i]);
                    //avoid = avoid + G.m - i;
                    //break;
                    int follower_number = 0;

                    follower_number = number[i];
                    for (auto iter = followers.begin(); iter != followers.end(); ++iter)  //处理followers
                    {
                        collected_followers[i][iter->first] = iter->second;
                        follower_number = follower_number + iter->second.size();
                    }
                    number[i] = follower_number;
                    ifcomputed[i] = true;

#pragma omp critical
                    {
                        if (follower_number > max)
                        {
                            selected_followers = collected_followers[i];
                            max = follower_number;
                            select = i;
                            //cout << max;
                        }


                        //输出本轮的计算进度
                        //if (i % 200000 == 0) cout << i << " " << std::flush;
                        //if (i % 1000000 == 0) cout << endl;
                    }

//#pragma omp critical
                    //{                        //输出本轮的计算进度
                        if (i % 200000 == 0) cout << i << " " << std::flush;
                        if (i % 1000000 == 0) cout << endl;
                    //}

                }

                //auto b = std::chrono::high_resolution_clock::now();               
                //auto e = std::chrono::high_resolution_clock::now();
                // cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;
                //followers_time = followers_time + std::chrono::duration_cast<std::chrono::microseconds>(e - b).count();
                //auto b5 = std::chrono::high_resolution_clock::now();
               
                //auto e5 = std::chrono::high_resolution_clock::now();
                //time2 = time2 + std::chrono::duration_cast<std::chrono::microseconds>(e5 - b5).count();

            }

        }
        cout << endl;

        auto e3 = std::chrono::high_resolution_clock::now();
        para_time = para_time + std::chrono::duration_cast<std::chrono::microseconds>(e3 - e2).count();

        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << "avoid recomputation times with upper bound" << avoid << endl;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;



        auto aaaa = std::chrono::high_resolution_clock::now();
        Marks::init(G.m + 10);
        reuseable_node = follower_reuse_update(select, &G, &Tree, &SLA_PLA, &containing_e, selected_followers);
        //reuseable_node = follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);
        auto aaa = std::chrono::high_resolution_clock::now();
        t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
        /*int partical=0;
        int full = 0;
        int unreuse = 0;*/
        // 统计reuseable的点
        //for (int i = 0; i < G.m; i++)
        //{   
        //    int reuse=0;  //统计能reuse的node

        //    for (int j = 0; j < SLA_PLA[i].first.size(); j++)
        //    {

        //        if (reuseable_node[i].find(SLA_PLA[i].first[j]) != reuseable_node[i].end())
        //        {
        //            reuse++;
        //        }
        //    }

        //    if (reuse == SLA_PLA[i].first.size()) full++;
        //    if (reuse < SLA_PLA[i].first.size()&&reuse!=0) partical++;
        //    if (reuse == 0&& SLA_PLA[i].first.size()!=0) unreuse++;
        //}

        //cout << " full reuseable edges: " << full << endl;
        //cout << " partical reuseable edges: " << partical << endl;
        //cout << " unreuseable edges: " << unreuse << endl;

        aaaa = std::chrono::high_resolution_clock::now();
        hull_pair = get_hull_pair(G, &max_layer);
        aaa = std::chrono::high_resolution_clock::now();
        h = h + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();



        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }


        // 调整树结构以及相关数据结构  把不能reuse的result删掉
        for (int i = 0; i < G.m; i++)
        {
            vector<int> del;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {
                //若树的id变了，或者不能reuse，则从结果集中删除
                if (Tree.find(iter->first) == Tree.end() || reuseable_node[i].find(iter->first) == reuseable_node[i].end())
                {
                    del.push_back(iter->first);
                }
            }


            for (int j = 0; j < del.size(); j++)
            {
                number[i] = number[i] - collected_followers[i][del[j]].size();
                collected_followers[i].erase(del[j]);
            }
        }



        for (int i = 0; i < G.m; i++)//将不能reuse的部分 ifcompute设置为false，重新计算
        {
            if (ifcomputed[i] == false)
            {
                reuseable_node[i].clear();
                collected_followers[i].clear();
                number[i] = 0;
            }
            int j;
            bool ifreuse = true;
            for (j = 0; j < SLA_PLA[i].first.size(); j++)
            {

                if (reuseable_node[i].find(SLA_PLA[i].first[j]) == reuseable_node[i].end())
                {
                    number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                    collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    ifreuse = false;
                }
            }

            //for (auto it = reuseable_node[i].begin(); it!= reuseable_node[i].end(); it++)
            //{
                //if (find(SLA_PLA[i].first.begin(), SLA_PLA[i].first.end(), *it) == SLA_PLA[i].first.end())
                //{
                   // number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                   // collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    //ifreuse = false;
               // }
           // }

            if (ifreuse == false)
            {
                ifcomputed[i] = false;
            }
        }

  

    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    // cout <<"total time" << fuck << endl;

    cout << " followers computation time:" << followers_time << endl;
    cout << "shrink_time:" << shrink_time << endl;
    //cout << "time: " << a << endl;
    cout << "tri time:" << tri_time << endl;
    cout << "tri search time:" << tri_search_time << endl;
    cout << "reuse time:" << t << endl;
    cout << "hull_pair_time: " << h << endl;
    cout << "para time" << para_time << endl;
    cout << "tree reconstruct time:" << tree_time << endl;
    cout << "classified_edges_time" << classified_edges_time << endl;
    //
    //cout << fuck << endl;
   // cout << "time1:" << time1 << endl;
    //cout << "time2" << time2 << endl;
    return res;
}


long long upper_bound_time = 0;
//long long classified_edges_time = 0;
//没有reuse的算法 有mark优化
inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_notree(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer)    //找某一条anchor edge的followers
{


    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;
    TriangleSet Tri;
    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类


    map<int, priority_queue<Edge>> classified_edges;   //第一个值为tree的id  第二个为对应layer层 的边集合

    //bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;
    //auto start_SLA1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        //if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        if(G.neighbor_hash[y].find(w)!=G.neighbor_hash[y].end())
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path
    //auto end_SLA1 = std::chrono::high_resolution_clock::now();
    //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();
   // classified_edges_time = classified_edges_time + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA1 - start_SLA1).count();



    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {


        //int treeid = iter->first;   //得到treeid
        //if (reuseable_node.find(treeid) != reuseable_node.end()) continue;


        //TreeNode node;

           //node= TCT.find(treeid)->second;
          // a++;


        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        //int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
       // std::fill(discard, discard + G.m+1, false);
       // std::fill(visited, visited + G.m+1, false);
       // std::fill(s, s + 100, 0);



        Marks::visited[anchor_edge] = Marks::visited_mark;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search


        //int K;
        int K = iter->first;
        //priority_queue<Edge> Q;
        //K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();



            // cout << e << endl;
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            int sup = get_support_upper_bound(G, e, hull_pair, suv);
            //auto end_SLA = std::chrono::high_resolution_clock::now();
            //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();
            //upper_bound_time = upper_bound_time + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {

                // auto start_SLA = std::chrono::high_resolution_clock::now();
                if (Marks::visited[e] != Marks::visited_mark)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合
                    //计算strong triangle
                    Marks::s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;
                    //auto start_SLA3 = std::chrono::high_resolution_clock::now();
                    for (auto ite = G.common_neighbor[pair<int,int>(u,v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                    //for (int i = 0; i < G.neighbor[u].size(); i++)   //将包含anchor的三角形的边按树结构分类
                    //{
                        //int w = G.neighbor[u][i];
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                        {
                            int e_1 = G.edge[pair<int, int>(u, w)];
                            int e_2 = G.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && Marks::discard[e_2] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }
                    //auto end_SLA3 = std::chrono::high_resolution_clock::now();
                    //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();
                   // BFS_time = BFS_time + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA3 - start_SLA3).count();

                    Marks::visited[e] = Marks::visited_mark;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();





            }

            else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            {

                Marks::discard[e] = Marks::discard_mark;   //不满足supportcheck的边将被丢弃
                Marks::s[e] = -1;  //设置为丢弃
                // cout << e << endl;
                 //vector<bool> proccessed(G.m, false);

                //vector<bool> used_to_suv(G.m + 1, false);
                //vector<bool> proccessed(G.m + 1, false);
                //memset(used_to_suv, false, sizeof(used_to_suv));
                //memset(proccessed, false, sizeof(proccessed));

                // cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                //auto start_SLA2 = std::chrono::high_resolution_clock::now();
                shrink_windows(G, e, &suv, Marks::s, hull_pair, K, anchor_edge, &Tri);
                //auto end_SLA2 = std::chrono::high_resolution_clock::now();
                //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();
                //shrink_time= shrink_time + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA2 - start_SLA2).count();


                Tri.clear();
                Marks::proccessed_mark++;
                Marks::used_to_suv_mark++;
                //更新因为discard边而受到影响的support.

            }





        }





        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[K].push_back(*it);
            // cout << "follower:" << k << endl;
        }



        suv.clear();
        Marks::discard_mark++;
        //munmap(discard, size * sizeof(bool));
        Marks::visited_mark++;
        //munmap(visited, size * sizeof(bool));
        //munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;



    }
    Marks::ifexist_mark++;
    //munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;
    return res;
}

//没有mark优化
inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_notree_no_mark(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer)    //找某一条anchor edge的followers
{

    int current_size = 0;
    TriangleSet Tri;
    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;

    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类


    map<int, priority_queue<Edge>> classified_edges;   //第一个值为k 第二个为对应layer层 的边集合

    bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
    {
        int w = G.neighbor[x][i];
        if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
        {
            int e_1 = G.edge[pair<int, int>(x, w)];
            int e_2 = G.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path




    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {


        //int heapid = iter->first;   //得到treeid
       // if (reuseable_node.find(treeid) != reuseable_node.end()) continue;


        //TreeNode node;

           //node= TCT.find(treeid)->second;
          // a++;


        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
       // bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
        // std::fill(discard, discard + G.m+1, false);
        // std::fill(visited, visited + G.m+1, false);
        // std::fill(s, s + 100, 0);
        // auto end_SLA = std::chrono::high_resolution_clock::now();
         //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();

         //fuck++;
        visited[anchor_edge] = true;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search


        int K = iter->first;

        //priority_queue<Edge> Q;
        //K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();

            current_size++;

            // cout << e << endl;
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            int sup = get_support_upper_bound_right(G, e, hull_pair, suv, discard);
            //auto end_SLA = std::chrono::high_resolution_clock::now();
            //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {
                if (visited[e] == true) fuck++;
                // auto start_SLA = std::chrono::high_resolution_clock::now();
                if (visited[e] == false)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合
                    //计算strong triangle
                    s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;
                    //cout << "e: " << e << "trussness: " << hull_pair[e].first << "layer:  " << hull_pair[e].second << endl;
                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;

                    for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                    //for (int i = 0; i < G.neighbor[u].size(); i++)   //将包含anchor的三角形的边按树结构分类
                    //{
                        //int w = G.neighbor[u][i];
                        //if (G.neighbor_hash[v].find(w) != G.neighbor_hash[v].end())   //找到一个三角形
                        {
                            int e_1 = G.edge[pair<int, int>(u, w)];
                            int e_2 = G.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && discard[e_1] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }

                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && discard[e_2] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && discard[e_1] == false)
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }




                    visited[e] = true;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();





            }

            else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            {

                discard[e] = true;   //不满足supportcheck的边将被丢弃
                s[e] = -1;  //设置为丢弃
                // cout << e << endl;
                 //vector<bool> proccessed(G.m, false);

                vector<bool> used_to_suv(G.m + 10, false);
                vector<bool> proccessed(G.m + 10, false);
                //memset(used_to_suv, false, sizeof(used_to_suv));
                //memset(proccessed, false, sizeof(proccessed));

                //cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                shrink_windows_right(G, e, &suv, discard, s, hull_pair, K, anchor_edge, &used_to_suv, &proccessed, &Tri);

                Tri.clear();

                //更新因为discard边而受到影响的support.

            }





        }





        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[K].push_back(*it);
            // cout << "follower:" << k << endl;
        }



        suv.clear();
         munmap(discard, size * sizeof(bool));
         munmap(visited, size * sizeof(bool));
         munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;



    }

    munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;

    //if (current_size < minmal_route_size) //统计路径的长度
    //    minmal_route_size = current_size;

    //if (current_size > maximal_route_size)
    //    maximal_route_size = current_size;

    //sum_size = sum_size + current_size;

    return res;
}



vector<int> Base_with_route(Graph& G, int b)   //BL+T+U+P
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    //TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);

    auto end = std::chrono::high_resolution_clock::now();




    while (b > 0)
    {


        // cout << b << endl;
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;

        Marks::init(G.m + 10);
        for (int i = 0; i < G.m; i++)
        {
            if (ifanchored[i] == true) continue;

            //if (G.trussness[i] == 2) continue;
            /*if (follower_upper_bound_ordered_edge[i].upper_bound < max)
            {
                avoid = avoid + G.m - i;
                break;
            }*/
            auto b = std::chrono::high_resolution_clock::now();
            std::unordered_map<int, vector<int>> followers;
            followers = Get_Followers_With_Triangle_Path_notree(G, i, hull_pair, max_layer);
            auto e = std::chrono::high_resolution_clock::now();
            // cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;
            followers_time = followers_time + std::chrono::duration_cast<std::chrono::microseconds>(e - b).count();

            int follower_number = 0;

            for (auto iter = followers.begin(); iter != followers.end(); iter++)  //处理followers
            {
                follower_number = follower_number + iter->second.size();
            }

            if (follower_number > max)
            {
                max = follower_number;
                select = i;
                selected_followers = followers;
            }

            if (i % 200000 == 0) cout << i << " " << std::flush;
            if (i % 1000000 == 0) cout << endl;

        }

        cout << endl;
        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;



        Update_trussness(&G, select, selected_followers);
        //follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);



        hull_pair = get_hull_pair(G, &max_layer);




        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }










    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;




    //cout << "maximal route size: " << maximal_route_size << endl;

    //cout << "minmal_route_size: " << minmal_route_size << endl;

    //cout << "sum of size: " << sum_size << endl;


    //maximal_route_size = 0;

    //minmal_route_size = INF;

    //sum_size = 0;
    cout << "followers time:" << followers_time << endl;
    cout << "upper bound time" << upper_bound_time << endl;
    cout << "BFS time" << BFS_time << endl;
    cout<<"shrink time  "<<shrink_time  << endl;
    cout << "hash_time" << hash_time << endl;
    cout << "suv time" << suv_time << endl;
    cout << "bool time" << boo_time << endl;
    cout << "init time" << init_time << endl;
    cout << "for time" << for_time << endl;



    cout << "maximal_route_size" << maximal_route_size << endl;
    cout << "minmal_route_size" << minmal_route_size << endl;
    cout << "sum_size" << sum_size << endl;
    return res;
}

vector<int> Base_with_route_para(Graph& G, int b, int thread_number)   //BL+T+U+P
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    //TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);

    auto end = std::chrono::high_resolution_clock::now();




    while (b > 0)
    {


        // cout << b << endl;
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;

        //Marks::init(G.m + 10);
#pragma omp parallel num_threads(thread_number)
        {
            static thread_local bool marks_inited = false;
            if (!marks_inited) {
                Marks::init(G.m + 10);
                marks_inited = true;
                a++;
            }
#pragma omp for schedule(dynamic) 
            for (int i = 0; i < G.m; i++)
            {
                if (ifanchored[i] == true) continue;

                //if (G.trussness[i] == 2) continue;
                /*if (follower_upper_bound_ordered_edge[i].upper_bound < max)
                {
                    avoid = avoid + G.m - i;
                    break;
                }*/
                //auto b = std::chrono::high_resolution_clock::now();
                std::unordered_map<int, vector<int>> followers;
                followers = Get_Followers_With_Triangle_Path_notree(G, i, hull_pair, max_layer);
                //auto e = std::chrono::high_resolution_clock::now();
                // cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;
                //followers_time = followers_time + std::chrono::duration_cast<std::chrono::microseconds>(e - b).count();

                int follower_number = 0;

                for (auto iter = followers.begin(); iter != followers.end(); iter++)  //处理followers
                {
                    follower_number = follower_number + iter->second.size();
                }
#pragma omp critical
                {
                    if (follower_number > max)
                    {
                        max = follower_number;
                        select = i;
                        selected_followers = followers;
                    }


                    if (i % 200000 == 0) cout << i << " " << std::flush;
                    if (i % 1000000 == 0) cout << endl;
                }

            }
        }
        cout << endl;
        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;



        Update_trussness(&G, select, selected_followers);
        //follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);



        hull_pair = get_hull_pair(G, &max_layer);




        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }










    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;




    //cout << "maximal route size: " << maximal_route_size << endl;

    //cout << "minmal_route_size: " << minmal_route_size << endl;

    //cout << "sum of size: " << sum_size << endl;


    //maximal_route_size = 0;

    //minmal_route_size = INF;

    //sum_size = 0;
    cout << "followers time:" << followers_time << endl;
    cout << "upper bound time" << upper_bound_time << endl;
    cout << "BFS time" << BFS_time << endl;
    cout << "shrink time  " << shrink_time << endl;
    cout << "hash_time" << hash_time << endl;
    cout << "suv time" << suv_time << endl;
    cout << "bool time" << boo_time << endl;
    cout << "init time" << init_time << endl;
    cout << "for time" << for_time << endl;
    return res;
}
//下面是scability test


vector<pair<int, int>> exportRandomEdges(unordered_map<pair<int, int>, int, PairHash, PairEqual> edge, float percentage) {
    // 用 set 来存储唯一的边 (按顺序存储)
    set<pair<int, int>> unique_edges;

    // 遍历 edge 中的所有边，确保 (min(u, v), max(u, v)) 只存一次
    for (const auto& e : edge) {
        int u = e.first.first;
        int v = e.first.second;
        unique_edges.insert({ min(u, v), max(u, v) });
    }

    // 将 unique_edges 转换为向量
    vector<pair<int, int>> edge_list(unique_edges.begin(), unique_edges.end());

    int total_edges = edge_list.size();
    int sample_size = total_edges * percentage;

    // 使用随机数生成器
    random_device rd;
    mt19937 gen(rd());
    shuffle(edge_list.begin(), edge_list.end(), gen);

    // 选取前 sample_size 条边
    vector<pair<int, int>> selected_edges(edge_list.begin(), edge_list.begin() + sample_size);

    return selected_edges;
}  //选边

vector<pair<int, int>> extractSubgraphFromRandomNodes(const unordered_map<pair<int, int>, int, PairHash, PairEqual> edge, float percentage) {   //选点


    unordered_set<int> nodes;  // 用于存储所有唯一的点标号

    // 遍历所有边
    for (const auto& e : edge) {
        int u = e.first.first;  // 边的第一个端点
        int v = e.first.second; // 边的第二个端点

        // 将两个端点分别加入 nodes 集合
        nodes.insert(u);
        nodes.insert(v);
    }

    // 将 unordered_set 转换为 vector，方便随机打乱
    vector<int> node_list(nodes.begin(), nodes.end());

    // 使用随机数生成器随机打乱 node_list
    random_device rd;
    mt19937 gen(rd());
    shuffle(node_list.begin(), node_list.end(), gen);

    // 计算需要选择的点数（20%）
    int total_nodes = node_list.size();
    int sample_size = total_nodes * percentage;
    if (sample_size == 0 && total_nodes > 0) sample_size = 1; // 保证至少选择1个点

    // 获取选中的 20% 点
    unordered_set<int> selected_nodes(node_list.begin(), node_list.begin() + sample_size);

    // 构造子图的边集合
    vector<pair<int, int>> subgraph_edges;

    // 遍历所有的边，检查两个端点是否都在 selected_nodes 中
    for (const auto& e : edge) {
        int u = e.first.first;
        int v = e.first.second;
        if (selected_nodes.count(u) && selected_nodes.count(v)) {
            subgraph_edges.push_back(e.first);  // 如果两个端点都在选中的节点中，加入边
        }
    }

    return subgraph_edges;
}


vector<int> AKT_Variant(Graph& G, int b, int k)   //包含了tree，path，和candidate剪枝和upper bound的算法
{

  /*  unordered_set<int> k_truss_node;

    for (int i = 0; i < G.m; i++)
    {
        int nid1 = G.edge2[i].first;
        int nid2 = G.edge2[i].second;
        if (G.trussness[i] >= k)
        {
            k_truss_node.insert(nid1);
            k_truss_node.insert(nid2);
        }
    }
    cout << "k_truss_node size before anchor " << k_truss_node.size() << endl;*/
    auto s = std::chrono::high_resolution_clock::now();
    //auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    TreeNode rootnode;
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<std::unordered_set<int>> reuseable_node(G.m);  //存放可以reuse的treenode

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers
    vector<int> number(G.m, 0);  //存放能扩大对应k-truss的followers数量
    vector<bool> ifcomputed(G.m, false);


    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);


    std::unordered_map<int, TreeNode> Tree;

    auto bb = std::chrono::high_resolution_clock::now();
    tree(G, G.edge2, -1, &Tree);
    auto bbbb = std::chrono::high_resolution_clock::now();
    //cout << std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count() << endl;
    cout << "tree construction finished ,time:  " << std::chrono::duration_cast<std::chrono::microseconds>(bbbb - bb).count() << endl;
    vector<int> containing_e = Get_treenode_containing_e(Tree, G);
    vector<pair<vector<int>, vector<int>>>  SLA_PLA = GET_SLA_PLA(containing_e, G);
    // vector<unordered_map<int, vector<int>>> LA = Get_LA(G, containing_e);

    cout << "data structure finished" << endl;
    //int sb = 0;
    auto end = std::chrono::high_resolution_clock::now();



    while (b > 0)
    {


        // cout << b << endl;
        int max = 0;
        int select = -1;
        int avoid = 0;
        std::unordered_map<int, vector<int>> selected_followers;


        //计算每条边的follower upper bound，并按从大到小的顺序处理。


        vector<edge_with_upperbound> follower_upper_bound_ordered_edge = get_follower_upper_bound(G, &Tree, SLA_PLA, collected_followers, reuseable_node, ifcomputed);

        //cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;
        //cout << "upper bound finished! construction time: " << std::chrono::duration_cast<std::chrono::microseconds>(aaa- aaaa).count() << endl;


        for (int i = 0; i < follower_upper_bound_ordered_edge.size(); i++)
        {
            if (ifanchored[follower_upper_bound_ordered_edge[i].eid] == true) continue;
            //cout << i << endl;
            //若发现可以reuse，则不再计算
            if (ifcomputed[follower_upper_bound_ordered_edge[i].eid] == true)
            {
                if (number[follower_upper_bound_ordered_edge[i].eid] > max)
                {
                    selected_followers = collected_followers[follower_upper_bound_ordered_edge[i].eid];
                    max = number[follower_upper_bound_ordered_edge[i].eid];
                    select = follower_upper_bound_ordered_edge[i].eid;
                }
                continue;
            }

            if (follower_upper_bound_ordered_edge[i].upper_bound < max)
            {
                avoid = avoid + G.m - i;
                break;
            }
            //auto b= std::chrono::high_resolution_clock::now();
            std::unordered_map<int, vector<int>> followers;
            followers = Get_Followers_With_Triangle_Path(G, follower_upper_bound_ordered_edge[i].eid, Tree, containing_e, hull_pair, max_layer, reuseable_node[follower_upper_bound_ordered_edge[i].eid]);
            //auto e = std::chrono::high_resolution_clock::now();
            //cout << std::chrono::duration_cast<std::chrono::microseconds>(e - b).count() << endl;


            int follower_number = 0;

            follower_number = number[follower_upper_bound_ordered_edge[i].eid];
            for (auto iter = followers.begin(); iter != followers.end(); ++iter)  //处理followers
            {
                collected_followers[follower_upper_bound_ordered_edge[i].eid][iter->first] = iter->second;
                follower_number = follower_number + iter->second.size();
            }
            //number[follower_upper_bound_ordered_edge[i].eid] = follower_number;
            ifcomputed[follower_upper_bound_ordered_edge[i].eid] = true;


            int ktrussfollower = 0;
            for (auto iter = followers.begin(); iter != followers.end(); ++iter)//统计新加入k-truss的边数量
            {
                if (iter->second.size() > 0)
                {
                    if (G.trussness[iter->second[0]] == k - 1)
                        ktrussfollower = ktrussfollower + iter->second.size();
                }
            }
            number[follower_upper_bound_ordered_edge[i].eid] = ktrussfollower;


            if (ktrussfollower > max)
            {
                selected_followers = collected_followers[follower_upper_bound_ordered_edge[i].eid];
                max = ktrussfollower;
                select = follower_upper_bound_ordered_edge[i].eid;
                //cout << max;
            }

            //if (follower_number > max)
            //{
            //    selected_followers = collected_followers[follower_upper_bound_ordered_edge[i].eid];
            //    max = follower_number;
            //    select = follower_upper_bound_ordered_edge[i].eid;
            //    //cout << max;
            //}

            //输出本轮的计算进度
            if (i % 200000 == 0) cout << i << " " << std::flush;
            if (i % 1000000 == 0) cout << endl;
        }
        cout << endl;

        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        // cout << "avoid recomputation times with upper bound" << avoid << endl;
        cout << select << "(" << G.edge2[select].first << " , " << G.edge2[select].second << ")" << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());

        cout << G.edge2[select].first << "   " << G.edge2[select].second << endl;
        //for (int i=0;i<followersres.size();i++)
        //{
            //cout << G.edge2[followersres[i]].first << "  " << G.edge2[followersres[i]].second << endl;
        //}

        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;



        //auto aaaa = std::chrono::high_resolution_clock::now();

        reuseable_node = follower_reuse_update(select, &G, &Tree, &SLA_PLA, &containing_e, selected_followers);
        //reuseable_node = follower_reuse(select, &G, &Tree, &SLA_PLA, &LA, &containing_e, selected_followers);
        //auto aaa = std::chrono::high_resolution_clock::now();
        //t = t + std::chrono::duration_cast<std::chrono::microseconds>(aaa - aaaa).count();
        //int partical = 0;
        //int full = 0;
        //int unreuse = 0;
        //// 统计reuseable的点
        //for (int i = 0; i < G.m; i++)
        //{
        //    int reuse = 0;  //统计能reuse的node

        //    for (int j = 0; j < SLA_PLA[i].first.size(); j++)
        //    {

        //        if (reuseable_node[i].find(SLA_PLA[i].first[j]) != reuseable_node[i].end())
        //        {
        //            reuse++;
        //        }
        //    }

        //    if (reuse == SLA_PLA[i].first.size()) full++;
        //    if (reuse < SLA_PLA[i].first.size() && reuse != 0) partical++;
        //    if (reuse == 0 && SLA_PLA[i].first.size() != 0) unreuse++;
        //}

        //cout << " full reuseable edges: " << full << endl;
        //cout << " partical reuseable edges: " << partical << endl;
        //cout << " unreuseable edges: " << unreuse << endl;

        hull_pair = get_hull_pair(G, &max_layer);




        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }


        // 调整树结构以及相关数据结构  把不能reuse的result删掉
        for (int i = 0; i < G.m; i++)
        {
            vector<int> del;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {
                //若树的id变了，或者不能reuse，则从结果集中删除
                if (Tree.find(iter->first) == Tree.end() || reuseable_node[i].find(iter->first) == reuseable_node[i].end())
                {
                    del.push_back(iter->first);
                }
            }


            for (int j = 0; j < del.size(); j++)
            {
                number[i] = number[i] - collected_followers[i][del[j]].size();
                collected_followers[i].erase(del[j]);
            }
        }



        for (int i = 0; i < G.m; i++)//将不能reuse的部分 ifproccess设置为false，重新计算
        {
            if (ifcomputed[i] == false)
            {
                reuseable_node[i].clear();
                collected_followers[i].clear();
                number[i] = 0;
            }
            int j;
            bool ifreuse = true;
            for (j = 0; j < SLA_PLA[i].first.size(); j++)
            {

                if (reuseable_node[i].find(SLA_PLA[i].first[j]) == reuseable_node[i].end())
                {
                    number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                    collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    ifreuse = false;
                }
            }

            //for (auto it = reuseable_node[i].begin(); it!= reuseable_node[i].end(); it++)
            //{
                //if (find(SLA_PLA[i].first.begin(), SLA_PLA[i].first.end(), *it) == SLA_PLA[i].first.end())
                //{
                   // number[i] = number[i] - collected_followers[i][SLA_PLA[i].first[j]].size();
                   // collected_followers[i][SLA_PLA[i].first[j]].clear();
                    //break;
                    //ifreuse = false;
               // }
           // }

            if (ifreuse == false)
            {
                ifcomputed[i] = false;
            }
        }



    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    //cout << "time: " << a << endl;
    //cout << fuck << endl;


   // unordered_set<int> k_truss_node;

   /* for (int i = 0; i < G.m; i++)
    {
        int nid1 = G.edge2[i].first;
        int nid2 = G.edge2[i].second;
        if (G.trussness[i] >= k)
        {
            k_truss_node.insert(nid1);
            k_truss_node.insert(nid2);
        }


    }
    cout << "k_truss_node size after anchor " << k_truss_node.size() << endl;*/

    return res;
}

vector<int> GreedyAKT(Graph G, Graph G2, int b, int k)
{

    vector<int> edges = AKT_Variant(G2, b, k);


    unordered_set<int> k_truss_node;

    for (int i = 0; i < G.m; i++)
    {
        int nid1 = G.edge2[i].first;
        int nid2 = G.edge2[i].second;
        if (G.trussness[i] >= k)
        {
            k_truss_node.insert(nid1);
            k_truss_node.insert(nid2);
        }
    }
    cout << "k_truss_node size before anchor " << k_truss_node.size() << endl;

    vector<int> anchor_node;

    vector<int> truss = G.k_truss(k); //计算以下anchor前的k-truss
    //anchor_node.push_back(13307);

    int round = 0;

    while (anchor_node.size() < b)
    {
        int best = 0;//存储最优节点编号
        int max = 0; //存储followers

        vector<int> t = G.get_truss_with_anchor_node(anchor_node, k);  //计算选择前的k-truss

        vector<int> candidate;
        candidate.push_back(G.edge2[edges[round]].first);
        candidate.push_back(G.edge2[edges[round]].second);

        for (int i = 0; i < candidate.size(); i++)
        {
            auto start_SLA = std::chrono::high_resolution_clock::now();
            if (find(anchor_node.begin(), anchor_node.end(), candidate[i]) == anchor_node.end())  //anchor的点不重复anchor
            {
                vector<int> anchor_after;
                anchor_after = anchor_node;
                anchor_after.push_back(candidate[i]);
                vector<int> tt = G.get_truss_with_anchor_node(anchor_after, k); //计算anchor这个点后的k-trtuss

                //int n = 0;
                //for (int j = 0; j < tt.size(); j++)
                //{
                //    if (find(t.begin(), t.end(), tt[j]) == t.end())
                //    {
                //        //n++;
                //        //cout << tt[j] << " " << endl;
                //        //cout << "trussness " << G.trussness[tt[j]] << endl;
                //    }
                //}
                //cout << n << endl;

                int gain = tt.size() - t.size();

                //if (gain != 0) cout << i << "  " << gain << endl;
                if (gain > max)
                {
                    best = candidate[i];
                    max = gain;
                    //cout << i << "  " << gain << endl;
                }
            }
            auto end_SLA = std::chrono::high_resolution_clock::now();
            //cout << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;
            if (max == 0)best = candidate[0];


        }


        cout << "max= " << max << endl;
        round++;


        anchor_node.push_back(best);

    }

    vector<int> ttt = G.get_truss_with_anchor_node(anchor_node, k);

    cout << "total increament: " << ttt.size() - truss.size() << endl;

    for (int i = 0; i < ttt.size(); i++)
    {
        int nid1 = G.edge2[ttt[i]].first;
        int nid2 = G.edge2[ttt[i]].second;
        //if (G.trussness[i] >= k)
        {
            k_truss_node.insert(nid1);
            k_truss_node.insert(nid2);
        }


    }
    cout << "k_truss_node size after anchor " << k_truss_node.size() << endl;
    return anchor_node;
}




//并行算法


vector<int> greedy_anchor_para(Graph& G, int b) // base算法，贪心框架
{
    auto start_SLA = std::chrono::high_resolution_clock::now();
    vector<int> anchorset;

    //int max_threads = omp_get_max_threads();



    omp_set_num_threads(1);

    while ((int)anchorset.size() < b)  // 每次选择一条提升最大的边
    {
        int best_eid = -1;
        int best_gain = 0;
        //auto start = std::chrono::high_resolution_clock::now();
        vector<int> trussness_before = G.computetruss(anchorset);
        vector<int> followers_before = compute_anchor_followers(G, anchorset, trussness_before);
        //auto end = std::chrono::high_resolution_clock::now();
       // cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << " us" << endl;

        // 收集候选边
        vector<int> candidate_edges;
        for (int i = 0; i <= G.edge2.size(); ++i) {
            if (std::find(anchorset.begin(), anchorset.end(), i) == anchorset.end())
                candidate_edges.push_back(i);
        }

        // 并行尝试每一条候选边
#pragma omp parallel
        {
            int local_max = 0;
            int local_eid = -1;

#pragma omp for schedule(dynamic)
            for (int k = 0; k < 200; ++k) {

                int i = candidate_edges[k];
                //cout <<"Proccessing: " << k << endl;
                vector<int> anchor_buffer = anchorset;
                anchor_buffer.push_back(i);

                auto start = std::chrono::high_resolution_clock::now();





                //compute trussness
                vector<int> trussness_after = G.computetruss(anchor_buffer);

                //vector<int> followers_after = compute_anchor_followers(G, anchor_buffer, truss);
                vector<int> followers_after = compute_anchor_followers(G, anchor_buffer, trussness_after);
                auto end = std::chrono::high_resolution_clock::now();
                //cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << " us" << endl;



                int gain = followers_after.size() - followers_before.size();
                if (gain > local_max) {
                    local_max = gain;
                    local_eid = i;
                   // cout << local_eid << "    " << local_eid << endl;
                }

            }



            // 用 critical 更新全局最优结果
#pragma omp critical
            {
                cout << "enter critical area" << endl;
                if (local_max > best_gain) {
                    best_gain = local_max;
                    best_eid = local_eid;
                }
            }
        }

        // 输出日志
        auto end_SLA = std::chrono::high_resolution_clock::now();
        cout << " total time: " << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << " us" << endl;
        cout << "Selected edge " << best_eid << " with gain " << best_gain << endl;

        // 更新 anchor 集
        if (best_eid != -1)
            anchorset.push_back(best_eid);
        else
            break;  // 没有更多可提升的边
    }

    return anchorset;
}

thread_local int cid = 1; //component的唯一id
//auto total_time = 0;


std::unordered_map<int, component> find_component(Graph& G) //找到所有三角形联通的hull component
{
    int count = 0;
    std::unordered_map<int, component> res; //存储边的id的结果集
    
    vector<bool> assigned(G.m + 1, false);

    queue<int> Q;

    for (int k = 3; k < G.Truss_Table.size(); k++)
    {
        if (G.Truss_Table[k].size() == 0) continue;

        for (int i = 0; i < G.Truss_Table[k].size(); i++)
        {
            int id = G.Truss_Table[k][i];
            //if (id == 0) cout << 0 << endl;
            if (assigned[id] == false)  //创建一个新的component
            {
                
                component comp;
                //comp.Init(G.m, G.n);
                comp.resize(G.n + 1, k);
                
                //comp.k = k;
                
                assigned[id] = true;
                Q.push(id);

                while (Q.empty() == false)
                {
                    int eid = Q.front();
                    Q.pop();
                    //if (eid == 0) cout << 0 << endl;
                    int x = G.edge2[eid].first;
                    int y = G.edge2[eid].second;

                    if (Marks::visited[eid]!=Marks::visited_mark)
                    {
                        //comp.edge2[eid] = G.edge2[eid];  //填充子图的edge
                        //comp.neighbor[x].push_back(y);
                        //comp.neighbor[y].push_back(x);
                        //comp.edge[pair<int, int>(x, y)] = eid;
                        //comp.edge[pair<int, int>(y, x)] = eid;
                        //comp.edge3.push_back(pair<int, int>(x, y));
                        comp.add_edge(x, y, eid);
                        //comp.edge3.push_back(pair<int, int>(x, y));
                        Marks::visited[eid]= Marks::visited_mark;
                        comp.edge3.insert(pair<int, int>(x, y));
                        comp.edge2.push_back(eid);
                        //comp.edge3_id.push_back(eid);
                    }

                    //if (comp.edge.find(pair<int, int>(x, y)) == comp.edge.end())
                    //{
                    //    //comp.edge2[eid] = G.edge2[eid];  //填充子图的edge
                    //    //comp.neighbor[x].push_back(y);
                    //    //comp.neighbor[y].push_back(x);
                    //    //comp.edge[pair<int, int>(x, y)] = eid;
                    //    //comp.edge[pair<int, int>(y, x)] = eid;
                    //    //comp.edge3.push_back(pair<int, int>(x, y));
                    //    comp.add_edge(x, y, eid);
                    //    //comp.edge3.push_back(pair<int, int>(x, y));
                    //    comp.edge3.insert(pair<int, int>(x, y));
                    //    comp.edge2.push_back(eid);
                    //}


                    //for (int j = 0; j < G.neighbor[x].size(); j++)
                    //{
                    //    int w = G.neighbor[x][j];
                    //    if (G.neighbor_hash[y].find(G.neighbor[x][j]) != G.neighbor_hash[y].end()) //找到公共邻居
                      for (auto ite = G.common_neighbor[pair<int, int>(x, y)].begin(); ite != G.common_neighbor[pair<int, int>(x, y)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                            {
                             int w = *ite;                        
                        {
                            //存储trussness相同的边id ，并进行广度优先搜索
                            //int eid1 = G.edge.find(pair<int, int>(x, G.neighbor[x][j]))->second;
                            //int eid2 = G.edge.find(pair<int, int>(y, G.neighbor[x][j]))->second;
                            int eid1 = G.edge.find(pair<int, int>(x, w))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, w))->second;
                            //int eid1 = G.edge3[encode_pair(x, w)];
                            //int eid2 = G.edge3[encode_pair(y, w)];
                            /*if (G.trussness[eid1] > k && G.trussness[eid2] > k)
                            {
                                comp.hsup[eid]++;
                                continue;
                            }*/

                            if (G.trussness[eid1] > k && Marks::visited[eid1]!=Marks::visited_mark)
                            {
                                //comp.edge2[eid1] = G.edge2[eid1];  //填充子图的edge
                                //comp.neighbor[x].push_back(G.neighbor[x][j]);
                                //comp.neighbor[G.neighbor[x][j]].push_back(x);
                                //comp.edge[pair<int, int>(x, G.neighbor[x][j])] = eid1;
                                //comp.edge[pair<int, int>(G.neighbor[x][j], x)] = eid1;
                                //comp.hedgeset[eid1] = true;
                                Marks::visited[eid1] = Marks::visited_mark;

                                comp.add_edge(x, w, eid1);
                            }

                            if (G.trussness[eid2] > k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                //comp.edge2[eid2] = G.edge2[eid2];  //填充子图的edge
                                //comp.neighbor[y].push_back(G.neighbor[x][j]);
                                //comp.neighbor[G.neighbor[x][j]].push_back(y);
                                //comp.edge[pair<int, int>(y, G.neighbor[x][j])] = eid2;
                                //comp.edge[pair<int, int>(G.neighbor[x][j], y)] = eid2;
                                //comp.hedgeset[eid2] = true;
                                Marks::visited[eid2] = Marks::visited_mark;
                                comp.add_edge(y, w, eid2);
                            }

                            if (G.trussness[eid1] < k && Marks::visited[eid1] != Marks::visited_mark)
                            {
                                //comp.edge2[eid1] = G.edge2[eid1];  //填充子图的edge
                                //comp.neighbor[x].push_back(G.neighbor[x][j]);
                                //comp.neighbor[G.neighbor[x][j]].push_back(x);
                                //comp.edge[pair<int, int>(x, G.neighbor[x][j])] = eid1;
                                //comp.edge[pair<int, int>(G.neighbor[x][j], x)] = eid1;
                                //comp.ledgeset[eid1] = true;
                                Marks::visited[eid1] = Marks::visited_mark;
                                comp.add_edge(x, w, eid1);
                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                //comp.edge2[eid2] = G.edge2[eid2];  //填充子图的edge
                                //comp.neighbor[y].push_back(G.neighbor[x][j]);
                                //comp.neighbor[G.neighbor[x][j]].push_back(y);
                                //comp.edge[pair<int, int>(y, G.neighbor[x][j])] = eid2;
                                //comp.edge[pair<int, int>(G.neighbor[x][j], y)] = eid2;
                                //comp.ledgeset[eid2] = true;
                                Marks::visited[eid2] = Marks::visited_mark;
                                comp.add_edge(y, w, eid2);
                                comp.edge2.push_back(eid2);
                            }


                            //if (G.trussness[eid1] > k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            //{
                            //    //comp.edge2[eid1] = G.edge2[eid1];  //填充子图的edge
                            //    //comp.neighbor[x].push_back(G.neighbor[x][j]);
                            //    //comp.neighbor[G.neighbor[x][j]].push_back(x);
                            //    //comp.edge[pair<int, int>(x, G.neighbor[x][j])] = eid1;
                            //    //comp.edge[pair<int, int>(G.neighbor[x][j], x)] = eid1;
                            //    //comp.hedgeset[eid1] = true;
                            //    comp.add_edge(x, w, eid1);
                            //}

                            //if (G.trussness[eid2] > k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            //{
                            //    //comp.edge2[eid2] = G.edge2[eid2];  //填充子图的edge
                            //    //comp.neighbor[y].push_back(G.neighbor[x][j]);
                            //    //comp.neighbor[G.neighbor[x][j]].push_back(y);
                            //    //comp.edge[pair<int, int>(y, G.neighbor[x][j])] = eid2;
                            //    //comp.edge[pair<int, int>(G.neighbor[x][j], y)] = eid2;
                            //    //comp.hedgeset[eid2] = true;
                            //    comp.add_edge(y, w, eid2);
                            //}

                            //if (G.trussness[eid1] < k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            //{
                            //    //comp.edge2[eid1] = G.edge2[eid1];  //填充子图的edge
                            //    //comp.neighbor[x].push_back(G.neighbor[x][j]);
                            //    //comp.neighbor[G.neighbor[x][j]].push_back(x);
                            //    //comp.edge[pair<int, int>(x, G.neighbor[x][j])] = eid1;
                            //    //comp.edge[pair<int, int>(G.neighbor[x][j], x)] = eid1;
                            //    //comp.ledgeset[eid1] = true;
                            //    comp.add_edge(x, w, eid1);
                            //    comp.edge2.push_back(eid1);
                            //}

                            //if (G.trussness[eid2] < k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            //{
                            //    //comp.edge2[eid2] = G.edge2[eid2];  //填充子图的edge
                            //    //comp.neighbor[y].push_back(G.neighbor[x][j]);
                            //    //comp.neighbor[G.neighbor[x][j]].push_back(y);
                            //    //comp.edge[pair<int, int>(y, G.neighbor[x][j])] = eid2;
                            //    //comp.edge[pair<int, int>(G.neighbor[x][j], y)] = eid2;
                            //    //comp.ledgeset[eid2] = true;
                            //    comp.add_edge(y, w, eid2);
                            //    comp.edge2.push_back(eid2);
                            //}

                            //if (assigned[eid1] == false && assigned[eid2] == false)//广度搜索component
                            //{

                            if (G.trussness[eid1] == k && assigned[eid1] == false)  //边trussness等于k
                            {
                                //hull_component.push_back(eid1);
                                Q.push(eid1);
                                assigned[eid1] = true;
                                //test[eid1]++;
                            }

                            if (G.trussness[eid2] == k && assigned[eid2] == false)
                            {
                                //hull_component.push_back(eid2);
                                Q.push(eid2);

                                assigned[eid2] = true;
                                //test[eid2]++;
                            }


                            //}

                        }
                    }
                }
                //auto start = std::chrono::high_resolution_clock::now();
                //comp.build();
                //auto end = std::chrono::high_resolution_clock::now();
                //total_time = total_time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
                //res[cid]=comp;
                
                res[cid] = std::move(comp);
                //comp.clear();
                cid++;
                //auto end = std::chrono::high_resolution_clock::now();
                //total_time = total_time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
            }

            Marks::visited_mark++;
        }
    }
    //cout << total_time << "total" << endl;
    return res;
}

long long total_time = 0;
//并行算法
//并行的算法


void maintain_hull_pair(Graph& G, int(*max),int minaltruss,int maxtruss,vector<pair<int, int>>* res)    //返回图中所有边的hull_pair
{
    auto time = 0;
    //auto start = std::chrono::high_resolution_clock::now();


//vector<pair<int, int>> res(G.m);                 //存储结果集

    vector<pair<int, int>> edges = G.edge2;     //复制边

    vector<int> sup = G.sup;

    vector<bool> del(G.m, false);    //标明该边是否被删除

    //for (int k = 3; k <= G.maxTrussness + 1; k++)
    //auto start = std::chrono::high_resolution_clock::now();
    for (int k = 3; k <= maxtruss+1; k++)
    {



        std::unordered_set<int> K_hull;
        K_hull.insert(G.Truss_Table[k - 1].begin(), G.Truss_Table[k - 1].end());   //得到k-1 hull 的所有边的边标号

        int layer = 1;      //记录层数
        //auto start = std::chrono::high_resolution_clock::now();
        while (K_hull.size() != 0)
        {



            queue<int> Q;


            for (auto iter = K_hull.begin(); iter != K_hull.end(); iter++)
            {

                if (sup[*iter] < k - 2)
                {
                    (*res)[*iter].first = k - 1;
                    (*res)[*iter].second = layer;
                    Q.push(*iter);
                }
            }

            //调整受影响的边支持度
            while (Q.size() > 0)
            {
                int a = Q.front();
                K_hull.erase(a);
                del[a] = true;    //该边标记为删除

                Q.pop();



                int x = G.edge2[a].first;
                int y = G.edge2[a].second;


                // if (G.neighbor[x].size() > G.neighbor[y].size()) {
                   //  int t = x;
                    // x = y;
                   //  y = t;
                 //}

                 //for (auto iter = G.common_neighbor[pair<int,int>(x,y)].begin(); iter != G.common_neighbor[pair<int, int>(x, y)].end(); iter++)   //计算受到影响的sup
                 //{
                 //    int w = *iter;
                for (int i = 0; i < G.neighbor[x].size(); i++)   //将包含anchor的三角形的边按树结构分类
                {
                    int w = G.neighbor[x][i];

                    int e1 = G.edge[pair<int, int>(x, w)];
                    if (del[e1] == true) continue;         //若一条边已被删除，则什么都不做

                    //if (neighbor_hash[y].find(*iter) != neighbor_hash[y].end())    //找到公共点，一个三角形
                    if (G.edge.find(pair<int, int>(y, w)) != G.edge.end())   //找到一个三角形
                    {
                        int e2 = G.edge[pair<int, int>(y, w)];
                        if (del[e2] == true) continue;      //边被删除，则表示该三角形已经不存在
                        sup[e2]--;

                        //e = G.edge[pair<int, int>(x, w)];
                        sup[e1]--;

                    }


                }

                // neighbor_hash[x].erase(y);
                // neighbor_hash[y].erase(x);

            }


            layer++;

        }
        //auto end = std::chrono::high_resolution_clock::now();
        //time = time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        //cout << "time" << time << endl;
        if (layer > (*max))
        {
            (*max) = layer;
        }

    }
    //cout << time << endl;

    //cout << "time" << time << endl;

    //return res;
}

void maintain_comp_hull_pair(component &comp, Graph& G, int(*max), vector<pair<int, int>>* res)    //返回图中所有边的hull_pair
{
    //先计算子图的支持度
    vector<int> sup(G.m + 1);

    for (auto it=comp.neighbors_map.begin(); it != comp.neighbors_map.end(); it++)   //两层循环访问存储有邻居信息的数组 i表示第几个节点 neighbor[i][j]表示第i个节点的邻居
    {
        int node = it->first;
        for (int j = 0; j < comp.neighbors(node).size(); ++j) {
            int w = comp.neighbors(node)[j];  //w表示i的一个邻居
            if (node > w)  //减少重复边遍历
            {
                int eid = comp.edge[pair<int, int>(node, w)];  //边(i,w)  eid保存边的标号
                if (G.trussness[eid] > comp.k)
                {
                    sup[eid] = INF; 
                    continue;
                }

                if (G.trussness[eid] < comp.k) continue;


                sup[eid] = 0; //将对应边的sup初始化为0
                //degree(u)>degree(v)
                int u = comp.neighbors(node).size() > comp.neighbors(w).size() ? node : w;  //比较g[i]与g[w]的规模，将size大的那个值赋给u
                int v = comp.neighbors(node).size() > comp.neighbors(w).size() ? w : node;  //size小的赋值给  v  此步骤为了减少遍历时间，每次只遍历那个长度小的数组

                //for (int k = 0; k < comp.neighbors(v).size(); ++k)  //寻找公共顶点
                //{
                //    if (comp.edge.find(pair<int, int>(u, comp.neighbors(v)[k])) != comp.edge.end())
                for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                {
                    int w = *ite;
                    {
                        int eid1 = comp.edge.find(pair<int, int>(u, w))->second;
                        int eid2 = comp.edge.find(pair<int, int>(v, w))->second;
                       /* int eid1 = comp.edge.find(pair<int, int>(u, comp.neighbors(v)[k]))->second;
                        int eid2 = comp.edge.find(pair<int, int>(v, comp.neighbors(v)[k]))->second;*/

                        //找到公共顶点  g[v][k]表示点v的邻居，那么edge（v,g[v][k]）一定存在，若再找到edge(u,g[v][k])存在，那么g[v][k]就表示是公共点，找到一个三角形。
                        if (G.trussness[eid1] >= comp.k && G.trussness[eid2] >= comp.k)
                        {
                            sup[eid]++;//增加对应的support值
                        }
                    }
                        
                        
                }
               
            }
        }
    }


//vector<pair<int, int>> res(G.m);                 //存储结果集
    vector<bool> del(G.m, false);    //标明该边是否被删除

    //for (int k = 3; k <= G.maxTrussness + 1; k++)
    //auto start = std::chrono::high_resolution_clock::now();
    

        int k = comp.k+1;

        std::unordered_set<int> K_hull;

        for (int i = 0; i < comp.edge2.size(); i++)
        {
            if(G.trussness[comp.edge2[i]] == comp.k)
            K_hull.insert(comp.edge2[i]);   //得到k-1 hull 的所有边的边标号
            if (G.trussness[comp.edge2[i]] < comp.k)
                del[comp.edge2[i]] = true;
        }
        

        int layer = 1;      //记录层数
        //auto start = std::chrono::high_resolution_clock::now();
        while (K_hull.size() != 0)
        {



            queue<int> Q;


            for (auto iter = K_hull.begin(); iter != K_hull.end(); iter++)
            {

                if (sup[*iter] < k - 2)
                {
                    (*res)[*iter].first = k - 1;
                    (*res)[*iter].second = layer;
                    Q.push(*iter);
                }
            }

            //调整受影响的边支持度
            while (Q.size() > 0)
            {
                int a = Q.front();
                K_hull.erase(a);
                del[a] = true;    //该边标记为删除

                Q.pop();



                int x = G.edge2[a].first;
                int y = G.edge2[a].second;


                // if (G.neighbor[x].size() > G.neighbor[y].size()) {
                   //  int t = x;
                    // x = y;
                   //  y = t;
                 //}

                for (auto iter = G.common_neighbor[pair<int,int>(x,y)].begin(); iter != G.common_neighbor[pair<int, int>(x, y)].end(); iter++)   //计算受到影响的sup
                {
                     int w = *iter;
                //for (int i = 0; i < comp.neighbors(x).size(); i++)   //将包含anchor的三角形的边按树结构分类
                //{
                //    int w = comp.neighbors(x)[i];
              
                    int e1 = comp.edge[pair<int, int>(x, w)];
                    if (del[e1] == true) continue;         //若一条边已被删除，则什么都不做

                    //if (neighbor_hash[y].find(*iter) != neighbor_hash[y].end())    //找到公共点，一个三角形
                    //if (comp.edge.find(pair<int, int>(y, w)) != comp.edge.end())   //找到一个三角形
                    {
                        int e2 = comp.edge[pair<int, int>(y, w)];
                        if (del[e2] == true) continue;      //边被删除，则表示该三角形已经不存在

                        
                        sup[e2]--;

                        //e = G.edge[pair<int, int>(x, w)];
                        sup[e1]--;

                    }


                }

                // neighbor_hash[x].erase(y);
                // neighbor_hash[y].erase(x);

            }


            layer++;

        }
        //auto end = std::chrono::high_resolution_clock::now();
        //time = time + std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        //cout << "time" << time << endl;
        if (layer > (*max))
        {
            (*max) = layer;
        }

    
    //cout << time << endl;

    //cout << "time" << time << endl;

    //return res;
}


//有mark优化的para

long long collect_time = 0;

void shrink_para(Graph& G, int discard_edge, std::unordered_set<int>* suv, int* sup, vector<pair<int, int>>& hull_pair, int K, int anchor_edge, TriangleSet* Tri, component* comp)  //递归方式调整存活的边的support。
{

    pair<int, int> edge = G.edge2[discard_edge];   //获取边
    int x = edge.first;
    int y = edge.second;
    //if (G.neighbor[x].size() > G.neighbor[y].size()) {
        //int t = x;
        //x = y;
        //y = t;
   // }
    std::vector<int> comm = G.common_neighbor[edge];
    //std::unordered_set<int> comm = G.common_neighbor[edge];
    //vector<bool> visit(G.n + 1, false);
    
    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)  // 遍历该边的所有公共邻居
    {
        int w = *iter;
    //for (int i = 0; i < (*comp).neighbors(x).size(); i++)  // 遍历该边的所有公共邻居
    //{
        //int w = (*comp).neighbors(x)[i];

        //visit[w] == true;
        // if (discard[e1] == true&&(*proccessed)[e1]==false) continue;   //若边已经被discrd，则该三角形不用处理
        //if ((*comp).edge.find(pair<int, int>(y, w)) != (*comp).edge.end())    //找到一个三角形
        //if ((*comp).neighbors_hashmap[y].find(w) != (*comp).neighbors_hashmap[y].end())
        {



            int e1 = G.edge[pair<int, int>(x, w)];
            int e2 = G.edge[pair<int, int>(y, w)];

            // if (G.trussness[e1] < G.trussness[anchor_edge] || G.trussness[e2] < G.trussness[anchor_edge]) continue;

            //if((discard[e2] == true && (*proccessed)[e2] == true) || (discard[e1] == true && (*proccessed)[e1] == true)) continue;
           /* if ((discard[e1] == true || discard[e2] == true))
            {
                if (discard[e1] == true &&(*used_to_suv)[e1]==true&&((*proccessed)[e1] == true)&& visit[w] == true) continue;

                if (discard[e2] == true &&(*used_to_suv)[e2]==true&&((*proccessed)[e2] == true)&& visit[w] == true) continue;
            }*/
            if ((*Tri).exists(x, y, w) == true) continue;//存储访问过的三角形)

            if (!((Marks::discard[e2] == Marks::discard_mark && Marks::proccessed[e2] != Marks::proccessed_mark) || (Marks::discard[e1] == Marks::discard_mark && Marks::proccessed[e1] != Marks::proccessed_mark)))
            {
                //if(discard[e1]==false&& (*proccessed)[e1] == false&& Marks::discard[e2]==Marks::discard_mark && (*proccessed)[e2] == false)

                if (hull_pair[e1].first > hull_pair[e2].first)  //e1 是trussness小的那条边
                {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;       //交换值
                }



                if (hull_pair[e1].first == hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)   //三条边trussness都相同的情况
                {




                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second <= hull_pair[discard_edge].second)//其他两条边层数相同并且在discard edge 外层 或本层
                    {
                        if (hull_pair[e1].second < hull_pair[e2].second)    //若两条边layer有大有小，且e1是小的那个  //则只处理e1
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)  //两条边都suv的情况下，都处理
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout <<discard_edge<< "  discard   " << e1 <<"   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                                if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                                {
                                    sup[e2]--;
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    if (sup[e2] < K - 1)
                                    {
                                        fuck++;
                                        Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                        Marks::discard[e2] = Marks::discard_mark;
                                        (*suv).erase(e2);
                                        //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                        shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);

                                    }
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second)    //若两条边layer有大有小，且e2是小的那个  //则只处理e2
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 <<"   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                                if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                                {
                                    sup[e1]--;
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    if (sup[e1] < K - 1)
                                    {
                                        fuck++;
                                        Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                        Marks::discard[e1] = Marks::discard_mark;
                                        (*suv).erase(e1);
                                        //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                        shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                        //continue;
                                    }
                                    continue;
                                }

                            }

                            if (Marks::used_to_suv[e2] == Marks::used_to_suv_mark && Marks::discard[e2] == Marks::discard_mark && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                            }

                            if (Marks::used_to_suv[e1] == Marks::used_to_suv_mark && Marks::discard[e1] == Marks::discard_mark && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                }
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)//如果两条边层数相同
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                    // continue;
                                }

                            }
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);

                                }
                                continue;

                            }


                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e1] == Marks::used_to_suv_mark)//新情况
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);

                                }
                                continue;

                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && Marks::used_to_suv[e2] == Marks::used_to_suv_mark)//新情况
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);

                                }
                                continue;

                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，e1在discard或更外层，e2在更内层
                    {



                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && Marks::discard[e2] != Marks::discard_mark)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //continue;
                            }

                        }

                        if ((*suv).find(e2) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && ((*suv).find(e1) != (*suv).end() || Marks::used_to_suv[e1] == Marks::used_to_suv_mark))
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                    Marks::discard[e2] = Marks::discard_mark;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);

                                }
                                continue; // linux上跑由于edge处理顺序不一致，不加这个会出错
                            }
                        }

                        if ((*suv).find(e2) == (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e2] == Marks::used_to_suv_mark && (*suv).find(e1) != (*suv).end())//新情况
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }
                        }


                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second && hull_pair[e1].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，一个在discard或更外层，一个在更内层
                    {


                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && Marks::discard[e1] != Marks::discard_mark)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }

                        }

                        if ((*suv).find(e1) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && ((*suv).find(e2) != (*suv).end() || Marks::used_to_suv[e2] == Marks::used_to_suv_mark))
                        {
                            if ((*suv).find(e1) != (*suv).end())
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                    Marks::discard[e1] = Marks::discard_mark;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                    //  continue;
                                }
                                continue; //new
                            }
                        }

                        if ((*suv).find(e1) == (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::used_to_suv[e1] == Marks::used_to_suv_mark && (*suv).find(e2) != (*suv).end())//新情况
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }
                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && Marks::discard[e1] != Marks::discard_mark && Marks::discard[e2] != Marks::discard_mark)   //都在内层
                    {
                        if ((*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }

                        }
                        if ((*suv).find(e2) != (*suv).end())
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //continue;
                            }
                            continue;//new

                        }

                    }  //??

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//新情况
                    {
                        if ((Marks::used_to_suv)[e1] == Marks::used_to_suv_mark && (*suv).find(e2) != (*suv).end())  //新情况
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //  continue;
                            }
                        }
                        if ((Marks::used_to_suv)[e2] == Marks::used_to_suv_mark && (*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }
                        }
                    }

                }

                if (hull_pair[e1].first < hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)  //有一条边trussness更大
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }

                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e2] = Marks::used_to_suv_mark;
                                Marks::discard[e2] = Marks::discard_mark;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para(G, e2, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                // continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //  continue;
                            }

                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && Marks::used_to_suv[discard_edge] == Marks::used_to_suv_mark)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                Marks::used_to_suv[e1] = Marks::used_to_suv_mark;
                                Marks::discard[e1] = Marks::discard_mark;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para(G, e1, suv, sup, hull_pair, K, anchor_edge, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                }
            }







        }


        //visit[w] = true;
    }

    Marks::proccessed[discard_edge] = Marks::proccessed_mark;

}

inline int get_support_upper_bound_para(Graph& G, int eid, vector<pair<int, int>>& hull_pair, std::unordered_set<int>& suv, component& comp)     //计算支持度上界
{


    pair<int, int> edge = G.edge2[eid];   //获取边

    int trussness_eid = hull_pair[eid].first;
    int layer_eid = hull_pair[eid].second;

    int x = edge.first;
    int y = edge.second;
    //cout << eid << endl;
   // if (G.neighbor[x].size() > G.neighbor[y].size()) {
     //   int t = x;
    //    x = y;
   //     y = t;
   // }
    int sup_upper = 0;



   // std::unordered_set<int> comm = G.common_neighbor[edge];


    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)    // 遍历该边的所有公共邻居
    {
        int w = *iter;
    //for (int i = 0; i < comp.neighbors(x).size(); i++)
    //{
        //int w = comp.neighbors(x)[i];
        //if (comp.neighbors_hashmap[y].find(w) != comp.neighbors_hashmap[y].end())
        {

            int eid1 = comp.edge[pair<int, int>(x, w)];

            int eid2 = comp.edge[pair<int, int>(y, w)];



            bool inner_1 = false;    //标注其他两条边是否是内层边
            bool suv_1 = false;      //是否是生存的边
            int trussness_eid1 = hull_pair[eid1].first;
            //if (trussness_eid1 < trussness_eid) continue;
            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;
            //if (trussness_eid2 < trussness_eid) continue;
            int layer_eid2 = hull_pair[eid2].second;


            if ((trussness_eid1 > trussness_eid) || (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) && Marks::discard[eid1] != Marks::discard_mark)) inner_1 = true;
            if (suv.find(eid1) != suv.end()) suv_1 = true;









            if ((trussness_eid2 > trussness_eid) || (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) && Marks::discard[eid2] != Marks::discard_mark)) inner_2 = true;
            if (suv.find(eid2) != suv.end()) suv_2 = true;




            if ((inner_1 || suv_1) && (inner_2 || suv_2))             //两条边都满足，则support upperbound++
            {
                sup_upper++;
            }

        }
    }

    return sup_upper;
}

inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_para(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer, component& comp)    //找某一条anchor edge的followers
{

    int current_size = 0;
    TriangleSet Tri;
    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;

    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类

    map<int, priority_queue<Edge>> classified_edges;   //第一个值为k 第二个为对应layer层 的边集合

    //bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));
    auto start11 = std::chrono::high_resolution_clock::now();
    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int i = 0; i < comp.neighbors(x).size(); i++)
    {
        int w = comp.neighbors(x)[i];
        if (comp.edge.find(pair<int, int>(y, w)) != comp.edge.end())   //找到一个三角形
        //if (comp.neighbors_hashmap[y].find(w) != comp.neighbors_hashmap[y].end())
    //for (auto ite = G.common_neighbor[pair<int, int>(x, y)].begin(); ite != G.common_neighbor[pair<int, int>(x, y)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
    //{
        //int w = *ite;
        {
            int e_1 = comp.edge[pair<int, int>(x, w)];
            int e_2 = comp.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Marks::ifexist[e_2] = Marks::ifexist_mark;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    Marks::ifexist[e_1] = Marks::ifexist_mark;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path
    auto end11 = std::chrono::high_resolution_clock::now();


    // 遍历边
   
    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));

   
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    collect_time = collect_time + std::chrono::duration_cast<std::chrono::microseconds>(end11 - start11).count();

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {
        int K = iter->first;
        if (K != comp.k) continue;
        //int heapid = iter->first;   //得到treeid
       // if (reuseable_node.find(treeid) != reuseable_node.end()) continue;
        //TreeNode node;
           //node= TCT.find(treeid)->second;
          // a++;
        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        //int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
        // std::fill(discard, discard + G.m+1, false);
        // std::fill(visited, visited + G.m+1, false);
        // std::fill(s, s + 100, 0);
        // auto end_SLA = std::chrono::high_resolution_clock::now();
         //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();

         //fuck++;
        //visited[anchor_edge] = true;
        Marks::visited[anchor_edge] = Marks::visited_mark;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search



        //priority_queue<Edge> Q;
        //K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();

            current_size++;

            //cout << e << endl;
           //auto start_SLA = std::chrono::high_resolution_clock::now();
            //auto start5 = std::chrono::high_resolution_clock::now();
            int sup = get_support_upper_bound_para(G, e, hull_pair, suv, comp);
            //auto end5 = std::chrono::high_resolution_clock::now();
            //support_time = support_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();




            if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {
                //if (visited[e] == true) fuck++;
                // auto start_SLA = std::chrono::high_resolution_clock::now();
                //cout << "e: " << e << "trussness: " << hull_pair[e].first << "layer:  " << hull_pair[e].second << endl;
                if (Marks::visited[e] != Marks::visited_mark)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合

                    Marks::s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                       // int t = v;
                      //  v = u;
                       // u = t;
                    //}
                    //vector<pair<int, int>> del;
                    //
                    //auto start6 = std::chrono::high_resolution_clock::now();
                   // for (int i = 0; i < comp.neighbors(u).size(); i++)
                    //{
                       // int w = comp.neighbors(u)[i];
                        //if (comp.edge.find(pair<int, int>(v, w)) != comp.edge.end())  //找到一个三角形
                       // if (comp.neighbors_hashmap[v].find(w) != comp.neighbors_hashmap[v].end())
                    for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        {
                            int e_1 = comp.edge[pair<int, int>(u, w)];
                            int e_2 = comp.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }

                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && Marks::discard[e_2] != Marks::discard_mark)   //weak triangle 的情况
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }
                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && Marks::discard[e_1] != Marks::discard_mark)
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);
                                    }

                                    if (Marks::visited[e_2] != Marks::visited_mark && Marks::ifexist[e_2] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_2] = Marks::ifexist_mark;
                                        classified_edges[K].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (Marks::visited[e_1] != Marks::visited_mark && Marks::ifexist[e_1] != Marks::ifexist_mark)
                                    {
                                        Marks::ifexist[e_1] = Marks::ifexist_mark;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }
                    //auto end6 = std::chrono::high_resolution_clock::now();
                    //BFS_time = BFS_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();

                    Marks::visited[e] = Marks::visited_mark;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();
            }

            else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            {

                Marks::discard[e] = Marks::discard_mark;   //不满足supportcheck的边将被丢弃
                Marks::s[e] = -1;  //设置为丢弃
                // cout << e << endl;
                 //vector<bool> proccessed(G.m, false);
                //vector<bool> used_to_suv(G.m + 1, false);
                //vector<bool> proccessed(G.m + 1, false);
                //memset(used_to_suv, false, sizeof(used_to_suv));
                //memset(proccessed, false, sizeof(proccessed));
                //cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                //auto start5 = std::chrono::high_resolution_clock::now();
                shrink_para(G, e, &suv, Marks::s, hull_pair, K, anchor_edge, &Tri, &comp);
                //auto end5 = std::chrono::high_resolution_clock::now();
                //shrink_time = shrink_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();


                //auto start8 = std::chrono::high_resolution_clock::now();
                Tri.clear();
                //auto end8 = std::chrono::high_resolution_clock::now();
                //Tri_clear_time = Tri_clear_time + std::chrono::duration_cast<std::chrono::microseconds>(end8 - start8).count();

                //auto start4 = std::chrono::high_resolution_clock::now();
                Marks::proccessed_mark++;
                Marks::used_to_suv_mark++;
                //auto end4 = std::chrono::high_resolution_clock::now();
                //nummap_time = nummap_time + std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();
                //更新因为discard边而受到影响的support.

            }





        }





        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[K].push_back(*it);
            // cout << "follower:" << k << endl;
        }


        //auto start10 = std::chrono::high_resolution_clock::now();
        suv.clear();
        //auto end10 = std::chrono::high_resolution_clock::now();
        //suv_clear_time = suv_clear_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

        // munmap(discard, size * sizeof(bool));
        // munmap(visited, size * sizeof(bool));
        // munmap(s, size * sizeof(int));
        //auto start6 = std::chrono::high_resolution_clock::now();
        Marks::discard_mark++;
        //delete[] discard;
        Marks::visited_mark++;
        //delete[] visited;
        //Marks::visited_mark++;
        //delete[] s;
       // auto end6 = std::chrono::high_resolution_clock::now();
        //nummap_time = nummap_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();


    }



    //munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;
    Marks::ifexist_mark++;
    // if (current_size < minmal_route_size) //统计路径的长度
    //     minmal_route_size = current_size;

    // if (current_size > maximal_route_size)
    //     maximal_route_size = current_size;
    int flag = 0;
    // sum_size = sum_size + current_size;
    //component c = comp;
    //// 遍历边
    //for (auto& e : c.edge) {
    //    if (e.second == 0)
    //    {
    //        cout << cid << endl;
    //        flag = 1;
    //    }

    //}
    return res;
}

//没有mark优化的para

void shrink_para_no_mark(Graph& G, int discard_edge, std::unordered_set<int>* suv, bool* discard, int* sup, vector<pair<int, int>>& hull_pair, int K, int anchor_edge, vector<bool>(*used_to_suv), vector<bool>(*proccessed), TriangleSet* Tri, component* comp)  //递归方式调整存活的边的support。
{

    pair<int, int> edge = G.edge2[discard_edge];   //获取边
    int x = edge.first;
    int y = edge.second;
    //if (G.neighbor[x].size() > G.neighbor[y].size()) {
        //int t = x;
        //x = y;
        //y = t;
   // }
   // std::unordered_set<int> comm = G.common_neighbor[edge];
    //vector<bool> visit(G.n + 1, false);


   // for (int i = 0; i < (*comp).neighbors(x).size(); i++)  // 遍历该边的所有公共邻居
    //{
       // int w = (*comp).neighbors(x)[i];

        //visit[w] == true;
        // if (discard[e1] == true&&(*proccessed)[e1]==false) continue;   //若边已经被discrd，则该三角形不用处理
        //if ((*comp).edge.find(pair<int, int>(y, w)) != (*comp).edge.end())    //找到一个三角形
    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)  // 遍历该边的所有公共邻居
    {
        int w = *iter;
        {



            int e1 = G.edge[pair<int, int>(x, w)];
            int e2 = G.edge[pair<int, int>(y, w)];

            // if (G.trussness[e1] < G.trussness[anchor_edge] || G.trussness[e2] < G.trussness[anchor_edge]) continue;

            //if((discard[e2] == true && (*proccessed)[e2] == true) || (discard[e1] == true && (*proccessed)[e1] == true)) continue;
           /* if ((discard[e1] == true || discard[e2] == true))
            {
                if (discard[e1] == true &&(*used_to_suv)[e1]==true&&((*proccessed)[e1] == true)&& visit[w] == true) continue;

                if (discard[e2] == true &&(*used_to_suv)[e2]==true&&((*proccessed)[e2] == true)&& visit[w] == true) continue;
            }*/
            if ((*Tri).exists(x, y, w) == true) continue;//存储访问过的三角形)

            if (!((discard[e2] == true && (*proccessed)[e2] == false) || (discard[e1] == true && (*proccessed)[e1] == false)))
            {
                //if(discard[e1]==false&& (*proccessed)[e1] == false&& discard[e2] == true && (*proccessed)[e2] == false)

                if (hull_pair[e1].first > hull_pair[e2].first)  //e1 是trussness小的那条边
                {
                    int temp = e1;
                    e1 = e2;
                    e2 = temp;       //交换值
                }



                if (hull_pair[e1].first == hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)   //三条边trussness都相同的情况
                {




                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second <= hull_pair[discard_edge].second)//其他两条边层数相同并且在discard edge 外层 或本层
                    {
                        if (hull_pair[e1].second < hull_pair[e2].second)    //若两条边layer有大有小，且e1是小的那个  //则只处理e1
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && discard[e2] == false)  //两条边都suv的情况下，都处理
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout <<discard_edge<< "  discard   " << e1 <<"   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                                if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                                {
                                    sup[e2]--;
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    if (sup[e2] < K - 1)
                                    {
                                        fuck++;
                                        (*used_to_suv)[e2] = true;
                                        discard[e2] = true;
                                        (*suv).erase(e2);
                                        //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                        shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);

                                    }
                                    continue;
                                }

                            }

                            if ((*used_to_suv)[e1] == true && discard[e1] == true && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                            }

                            if ((*used_to_suv)[e2] == true && discard[e2] == true && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                            }
                        }

                        if (hull_pair[e1].second > hull_pair[e2].second)    //若两条边layer有大有小，且e2是小的那个  //则只处理e2
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && discard[e1] == false)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 <<"   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                                if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                                {
                                    sup[e1]--;
                                    if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                    if (sup[e1] < K - 1)
                                    {
                                        fuck++;
                                        (*used_to_suv)[e1] = true;
                                        discard[e1] = true;
                                        (*suv).erase(e1);
                                        //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                        shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                        //continue;
                                    }
                                    continue;
                                }

                            }

                            if ((*used_to_suv)[e2] == true && discard[e2] == true && (*suv).find(e1) != (*suv).end()) //新情况
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                            }

                            if ((*used_to_suv)[e1] == true && discard[e1] == true && (*suv).find(e2) != (*suv).end()) //新情况
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                }
                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && discard[e1] == false && discard[e2] == false)//如果两条边层数相同
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                    // continue;
                                }

                            }
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);

                                }
                                continue;

                            }


                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && (*used_to_suv)[e1] == true)//新情况
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);

                                }
                                continue;

                            }
                        }

                        if (hull_pair[e1].second == hull_pair[e2].second && (*used_to_suv)[e2] == true)//新情况
                        {
                            if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);

                                }
                                continue;

                            }
                        }
                    }

                    if (hull_pair[e1].second <= hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，e1在discard或更外层，e2在更内层
                    {



                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge && discard[e2] == false)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //continue;
                            }

                        }

                        if ((*suv).find(e2) != (*suv).end() && (*used_to_suv)[discard_edge] == true && ((*suv).find(e1) != (*suv).end() || (*used_to_suv)[e1] == true))
                        {
                            if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                            {
                                sup[e2]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e2] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e2] = true;
                                    discard[e2] = true;
                                    (*suv).erase(e2);
                                    //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);

                                }
                                continue; // linux上跑由于edge处理顺序不一致，不加这个会出错
                            }
                        }

                        if ((*suv).find(e2) == (*suv).end() && (*used_to_suv)[discard_edge] == true && (*used_to_suv)[e2] == true && (*suv).find(e1) != (*suv).end())//新情况
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }
                        }


                    }

                    if (hull_pair[e2].second <= hull_pair[discard_edge].second && hull_pair[e1].second > hull_pair[discard_edge].second)//其他两条边层数一大一小，一个在discard或更外层，一个在更内层
                    {


                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge && discard[e1] == false)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }

                        }

                        if ((*suv).find(e1) != (*suv).end() && (*used_to_suv)[discard_edge] == true && ((*suv).find(e2) != (*suv).end() || (*used_to_suv)[e2] == true))
                        {
                            if ((*suv).find(e1) != (*suv).end())
                            {
                                sup[e1]--;
                                if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                                if (sup[e1] < K - 1)
                                {
                                    fuck++;
                                    (*used_to_suv)[e1] = true;
                                    discard[e1] = true;
                                    (*suv).erase(e1);
                                    //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                    shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                    //  continue;
                                }
                                continue; //new
                            }
                        }

                        if ((*suv).find(e1) == (*suv).end() && (*used_to_suv)[discard_edge] == true && (*used_to_suv)[e1] == true && (*suv).find(e2) != (*suv).end())//新情况
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }
                        }

                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true && discard[e1] == false && discard[e2] == false)   //都在内层
                    {
                        if ((*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }

                        }
                        if ((*suv).find(e2) != (*suv).end())
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //continue;
                            }
                            continue;//new

                        }

                    }  //??

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && hull_pair[e2].second > hull_pair[discard_edge].second)//新情况
                    {
                        if (((*used_to_suv))[e1] == true && (*suv).find(e2) != (*suv).end())  //新情况
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //  continue;
                            }
                        }
                        if (((*used_to_suv))[e2] == true && (*suv).find(e1) != (*suv).end())
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }
                        }
                    }

                }

                if (hull_pair[e1].first < hull_pair[e2].first && hull_pair[discard_edge].first == hull_pair[e1].first && e1 != anchor_edge && e2 != anchor_edge)  //有一条边trussness更大
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                    if (hull_pair[e1].second > hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && (*used_to_suv)[discard_edge] == true && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e1 && hull_pair[e2].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e2].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }

                        }
                    }

                    if (hull_pair[e2].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true)
                    {
                        if ((*suv).find(e2) != (*suv).end() && e2 != anchor_edge)
                        {
                            sup[e2]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e2] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e2] = true;
                                discard[e2] = true;
                                (*suv).erase(e2);
                                //cout << discard_edge << "  discard   " << e2 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e2, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                // continue;
                            }

                        }
                    }
                }

                if (anchor_edge == e2 && hull_pair[e1].first == hull_pair[discard_edge].first)  //如果有两条的trussness相等  有一条为anchor edge
                {
                    if (hull_pair[e1].second <= hull_pair[discard_edge].second)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //  continue;
                            }

                        }
                    }

                    if (hull_pair[e1].second > hull_pair[discard_edge].second && (*used_to_suv)[discard_edge] == true)
                    {
                        if ((*suv).find(e1) != (*suv).end() && e1 != anchor_edge)
                        {
                            sup[e1]--;
                            if ((*Tri).exists(x, y, w) == false)  (*Tri).insert(x, y, w);//存储访问过的三角形
                            if (sup[e1] < K - 1)
                            {
                                fuck++;
                                (*used_to_suv)[e1] = true;
                                discard[e1] = true;
                                (*suv).erase(e1);
                                //cout << discard_edge << "  discard   " << e1 << "   " << fuck << endl;
                                shrink_para_no_mark(G, e1, suv, discard, sup, hull_pair, K, anchor_edge, used_to_suv, proccessed, Tri, comp);
                                //  continue;
                            }

                        }
                    }
                }
            }







        }


        //visit[w] = true;
    }

    (*proccessed)[discard_edge] = true;

}

inline int get_support_upper_bound_para_no_mark(Graph& G, int eid, vector<pair<int, int>>& hull_pair, std::unordered_set<int>& suv, bool* discard, component& comp)     //计算支持度上界
{


    pair<int, int> edge = G.edge2[eid];   //获取边

    int trussness_eid = hull_pair[eid].first;
    int layer_eid = hull_pair[eid].second;

    int x = edge.first;
    int y = edge.second;
    //cout << eid << endl;
   // if (G.neighbor[x].size() > G.neighbor[y].size()) {
     //   int t = x;
    //    x = y;
   //     y = t;
   // }
    int sup_upper = 0;



    //std::unordered_set<int> comm = G.common_neighbor[edge];


    //for (auto iter = comm.begin(); iter != comm.end(); iter++)    // 遍历该边的所有公共邻居
    //{
    //for (int i = 0; i < comp.neighbors(x).size(); i++)
    //{
        //int w = comp.neighbors(x)[i];
        //if (comp.edge.find(pair<int, int>(y, w)) != comp.edge.end())
    for (auto iter = G.common_neighbor[edge].begin(); iter != G.common_neighbor[edge].end(); iter++)    // 遍历该边的所有公共邻居
    {
        int w = *iter;
        {

            int eid1 = comp.edge[pair<int, int>(x, w)];

            int eid2 = comp.edge[pair<int, int>(y, w)];



            bool inner_1 = false;    //标注其他两条边是否是内层边
            bool suv_1 = false;      //是否是生存的边
            int trussness_eid1 = hull_pair[eid1].first;
            //if (trussness_eid1 < trussness_eid) continue;
            int layer_eid1 = hull_pair[eid1].second;
            bool inner_2 = false;
            bool suv_2 = false;
            int trussness_eid2 = hull_pair[eid2].first;
            //if (trussness_eid2 < trussness_eid) continue;
            int layer_eid2 = hull_pair[eid2].second;


            if ((trussness_eid1 > trussness_eid) || (((trussness_eid1 == trussness_eid) && layer_eid1 >= layer_eid) && discard[eid1] == false)) inner_1 = true;
            if (suv.find(eid1) != suv.end()) suv_1 = true;









            if ((trussness_eid2 > trussness_eid) || (((trussness_eid2 == trussness_eid) && layer_eid2 >= layer_eid) && discard[eid2] == false)) inner_2 = true;
            if (suv.find(eid2) != suv.end()) suv_2 = true;




            if ((inner_1 || suv_1) && (inner_2 || suv_2))             //两条边都满足，则support upperbound++
            {
                sup_upper++;
            }

        }
    }

    return sup_upper;
}

inline std::unordered_map<int, vector<int>> Get_Followers_With_Triangle_Path_para_no_mark(Graph& G, int& anchor_edge, vector<pair<int, int>>& hull_pair, int& max_layer, component& comp)    //找某一条anchor edge的followers
{

    int current_size = 0;
    TriangleSet Tri;
    const int size = G.m + 1;
    //vector<std::unordered_set<int>> neighbor_hash = G.neighbor_hash;

    std::unordered_map<int, vector<int>> res;     //存储生存的边，也就是跟随者,对follower按照树结构进行分类


    map<int, priority_queue<Edge>> classified_edges;   //第一个值为k 第二个为对应layer层 的边集合

    bool* ifexist = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //vector<bool> ifexist(size, false);
    //bool* ifexist = new bool[size]();
    //bool ifexist[G.m];  //标记该边是已经在待处理的集合中  哈希存储加速计算
    //memset(ifexist, false, sizeof(ifexist));

    int x = G.edge2[anchor_edge].first;
    int y = G.edge2[anchor_edge].second;

    for (int i = 0; i < comp.neighbors(x).size(); i++)
    {
        int w = comp.neighbors(x)[i];
        if (comp.edge.find(pair<int, int>(y, w)) != comp.edge.end())   //找到一个三角形
        {
            int e_1 = comp.edge[pair<int, int>(x, w)];
            int e_2 = comp.edge[pair<int, int>(y, w)];


            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
            {
                int temp = e_1;
                e_1 = e_2;
                e_2 = temp;       //交换值
            }


            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[anchor_edge].first)      //若三角形的其他两条边trussness和anchor边一样大  
            {
                if (hull_pair[e_1].second > hull_pair[anchor_edge].second && hull_pair[e_2].second > hull_pair[anchor_edge].second)  //并且这两条边在anchor_edge的内层
                {

                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {

                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        buffer.push(e2);
                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                        classified_edges[hull_pair[anchor_edge].first].push(e2);  //将该边存入对应队列
                    }



                }
            }


            if (hull_pair[anchor_edge].first == hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>anchor_edge
            {
                if (hull_pair[anchor_edge].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[anchor_edge].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);

                        classified_edges[hull_pair[anchor_edge].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[anchor_edge].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

            if (hull_pair[anchor_edge].first < hull_pair[e_1].first && hull_pair[anchor_edge].first < hull_pair[e_2].first)    //另外两条边的trussness都比anchoredge大
            {
                if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_2].first != INF)  //另外两条边的trussness一样大
                {
                    ifexist[e_1] = true;
                    ifexist[e_2] = true;
                    Edge e1, e2;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    e2.id = e_2;
                    e2.layer = hull_pair[e_2].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }

                    if (classified_edges.find(hull_pair[e_2].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e2);
                        classified_edges[hull_pair[e_2].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_2].first].push(e2);  //将该边存入对应队列
                    }

                }

                if (hull_pair[e_1].first < hull_pair[e_2].first)   //另外两条边的trussness一大一小
                {
                    ifexist[e_1] = true;
                    Edge e1;
                    e1.id = e_1;
                    e1.layer = hull_pair[e_1].second;
                    if (classified_edges.find(hull_pair[e_1].first) == classified_edges.end())   //若map中没有
                    {
                        priority_queue<Edge> buffer;
                        buffer.push(e1);
                        classified_edges[hull_pair[e_1].first] = buffer;
                    }
                    else
                    {
                        classified_edges[hull_pair[e_1].first].push(e1);  //将该边存入对应队列
                    }
                }
            }

        }
    }
    //广度搜索每个树节点的path




    //bool discard[G.m];
    //bool visited[G.m];

    //memset(discard, false, sizeof(discard));
    //memset(visited, false, sizeof(visited));
    //memset(s, 0, sizeof(s));


    int a = 0;
    std::unordered_set<int> suv;            //以哈希表的形式存储存活的边
    //unordered_set<int> discard;
    //unordered_set<int> visited;

    for (auto iter = classified_edges.begin(); iter != classified_edges.end(); iter++)   //一次处理一个treenode
    {
        int K = iter->first;
        if (K != comp.k) continue;
        //int heapid = iter->first;   //得到treeid
       // if (reuseable_node.find(treeid) != reuseable_node.end()) continue;
        //TreeNode node;
           //node= TCT.find(treeid)->second;
          // a++;
        //if (!classified_edges[treeid].empty())

           // auto start_SLA = std::chrono::high_resolution_clock::now();

            //vector<bool> discard(size, false);
            //vector<bool> visited(size, false);
        int* s = (int*)mmap(nullptr, size * sizeof(int), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* visited = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        bool* discard = (bool*)mmap(nullptr, size * sizeof(bool), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
        //bool* discard = new bool[size]();
        //bool* visited = new bool[size]();      //标记该边是否处理过
        //int* s = new int[size]();
        // std::fill(discard, discard + G.m+1, false);
        // std::fill(visited, visited + G.m+1, false);
        // std::fill(s, s + 100, 0);
        // auto end_SLA = std::chrono::high_resolution_clock::now();
         //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();

         //fuck++;
        visited[anchor_edge] = true;
        suv.insert(anchor_edge);   //设置anchor edge为存活.
        //vector<int> s(G.m + 1, 0);                    //存储边的support upper bound, 初始化为0


        //进行layer by layer search



        //priority_queue<Edge> Q;
        //K = G.trussness[classified_edges[treeid].top().id];

        while (classified_edges[K].size() != 0)
        {

            int e = classified_edges[K].top().id;
            classified_edges[K].pop();

            current_size++;

            //cout << e << endl;
           //auto start_SLA = std::chrono::high_resolution_clock::now();
            int sup = get_support_upper_bound_para_no_mark(G, e, hull_pair, suv, discard, comp);
            //auto end_SLA = std::chrono::high_resolution_clock::now();
            //fuck = fuck + std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count();



            if (sup >= K - 1)                       //若support upper最大的边满足要求，则处理该边
            {
                //if (visited[e] == true) fuck++;
                // auto start_SLA = std::chrono::high_resolution_clock::now();
                //cout << "e: " << e << "trussness: " << hull_pair[e].first << "layer:  " << hull_pair[e].second << endl;
                if (visited[e] == false)             //防止重复计算
                {
                    suv.insert(e);                     //加入suv集合

                    s[e] = sup;
                    int u = G.edge2[e].first;
                    int v = G.edge2[e].second;

                    //if (G.neighbor_hash[v].size() < G.neighbor_hash[u].size())   //比较两者度数，把邻居数量多的赋给x
                    //{
                    //    int t = v;
                    //    v = u;
                    //    u = t;
                    //}
                    //vector<pair<int, int>> del;
                    //

                    //for (int i = 0; i < comp.neighbors(u).size(); i++)
                    //{
                    //    int w = comp.neighbors(u)[i];
                    //    if (comp.edge.find(pair<int, int>(v, w)) != comp.edge.end())  //找到一个三角形
                    for (auto ite = G.common_neighbor[pair<int, int>(u, v)].begin(); ite != G.common_neighbor[pair<int, int>(u, v)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        {
                            int e_1 = comp.edge[pair<int, int>(u, w)];
                            int e_2 = comp.edge[pair<int, int>(v, w)];




                            if (hull_pair[e_1].first > hull_pair[e_2].first)  //e_1是trussness小的那条边
                            {
                                int temp = e_1;
                                e_1 = e_2;
                                e_2 = temp;       //交换值
                            }
                            Edge e1, e2;
                            e1.id = e_1;
                            e1.layer = hull_pair[e_1].second;
                            e2.id = e_2;
                            e2.layer = hull_pair[e_2].second;

                            if (hull_pair[e_1].first == hull_pair[e_2].first && hull_pair[e_1].first == hull_pair[e].first)      //若三角形的其他两条边trussness和e边一样大  
                            {
                                if (hull_pair[e_1].second > hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second)  //并且这两条边在anchor_edge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }
                                }

                                if (hull_pair[e_1].second == hull_pair[e].second && hull_pair[e_2].second > hull_pair[e].second && discard[e_1] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);  //将该边存入对应队列
                                    }

                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second > hull_pair[e].second && discard[e_2] == false)   //weak triangle 的情况
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }
                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }

                                if (hull_pair[e_2].second == hull_pair[e].second && hull_pair[e_1].second == hull_pair[e].second && discard[e_1] == false)
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);
                                    }

                                    if (visited[e_2] == false && ifexist[e_2] == false)
                                    {
                                        ifexist[e_2] = true;
                                        classified_edges[K].push(e2);
                                    }

                                }
                            }

                            if (hull_pair[e].first == hull_pair[e_1].first && hull_pair[e].first < hull_pair[e_2].first)                // 三条边trussness大小是anchor_edge=e_1  e_2>e_1  e_2>e
                            {
                                if (hull_pair[e].second < hull_pair[e_1].second)    //并且在anchoredge的内层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }

                                if (hull_pair[e].second == hull_pair[e_1].second)    //并且在anchoredge的本层
                                {
                                    if (visited[e_1] == false && ifexist[e_1] == false)
                                    {
                                        ifexist[e_1] = true;
                                        classified_edges[K].push(e1);  //将该边存入对应队列
                                    }

                                }
                            }


                        }       //找三角形

                    }


                    visited[e] = true;
                    // Q.erase(std::remove(Q.begin(), Q.end(), eid_maxsup), Q.end());    //处理完就从Q集合中删除

                }
                //auto end_SLA = std::chrono::high_resolution_clock::now();





            }

            else   //若support upper最大的边都不满足要求，则将Q集合中其他的边设置为丢弃
            {

                discard[e] = true;   //不满足supportcheck的边将被丢弃
                s[e] = -1;  //设置为丢弃
                // cout << e << endl;
                 //vector<bool> proccessed(G.m, false);

                vector<bool> used_to_suv(G.m + 1, false);
                vector<bool> proccessed(G.m + 1, false);
                //memset(used_to_suv, false, sizeof(used_to_suv));
                //memset(proccessed, false, sizeof(proccessed));

                //cout << "root discard:" << e << "  " << hull_pair[e].first << "  " << hull_pair[e].second << endl;
                shrink_para_no_mark(G, e, &suv, discard, s, hull_pair, K, anchor_edge, &used_to_suv, &proccessed, &Tri, &comp);

                Tri.clear();


                //更新因为discard边而受到影响的support.

            }





        }





        for (auto it = suv.begin(); it != suv.end(); it++)
        {
            if ((*it) != anchor_edge)
                res[K].push_back(*it);
            // cout << "follower:" << k << endl;
        }



         suv.clear();
         munmap(discard, size * sizeof(bool));
         munmap(visited, size * sizeof(bool));
         munmap(s, size * sizeof(int));
        //delete[] discard;
        //delete[] visited;
        //delete[] s;



    }

    munmap(ifexist, size * sizeof(bool));
    //delete[] ifexist;

    // if (current_size < minmal_route_size) //统计路径的长度
    //     minmal_route_size = current_size;

    // if (current_size > maximal_route_size)
    //     maximal_route_size = current_size;

    // sum_size = sum_size + current_size;

    return res;
}


long long rebuild_time = 0;
long long pos_time = 0;
long long res_del_time = 0;
long long expire_time = 0;
//long long insert_time = 0;
//long long erase_time = 0;
long long comp_insert_time = 0;
long long trussness_update_time = 0;

long long recompute = 0;
long long recompute_edges = 0;
vector<int> component_reuse(Graph &G,int anchor_edge, std::unordered_map<int, vector<int>> &followers, std::unordered_map<int, component>* comp, vector<std::unordered_map<int, vector<int>>> *collected_followers)
{
    vector<int> res;  //返回要重新计算的component id
    if (anchor_edge == -1)//传入-1则为第一轮计算，没有reuse的结果
    {
       
        for (auto iter = (*comp).begin(); iter != (*comp).end(); iter++)
        {
            res.push_back(iter->first);
        }

        return res;
    }
    auto start7 = std::chrono::high_resolution_clock::now();
    Update_trussness(&G, anchor_edge, followers);
    vector<bool> assigned(G.m+1,false);
    //vector<int> assigned[]
   // std::unordered_map<int, component> comp = find_component(G);
    std::unordered_map<int, component> new_comp;
    vector<int> expired;
    //存储边在几号component里
    vector<vector<int>> comp_pos(G.m + 10);//edge_id[x]
    auto end7 = std::chrono::high_resolution_clock::now();
    trussness_update_time = trussness_update_time + std::chrono::duration_cast<std::chrono::microseconds>(end7 - start7).count();


    auto start1 = std::chrono::high_resolution_clock::now();
    for (auto iter = (*comp).begin(); iter != (*comp).end(); iter++)
    {
        //int comp_id = iter->first;
        for (auto it = iter->second.edge.begin(); it != iter->second.edge.end(); ++it) {
           
            int u = it->first.first;
            int v = it->first.second;
            int eid = it->second;
            //if (eid == 0) cout << "compid:" << iter->first <<"comp.k" << iter->second.k<< endl;
            //auto start1 = std::chrono::high_resolution_clock::now();
            if (std::find(comp_pos[eid].begin(), comp_pos[eid].end(), iter->first) == comp_pos[eid].end())
            {
                comp_pos[eid].push_back(iter->first);
            }
            //auto end1 = std::chrono::high_resolution_clock::now();
            //pos_time = pos_time + std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
        }
    }
    auto end1 = std::chrono::high_resolution_clock::now();
    cout <<"pos get time: " << std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count() << endl;
    pos_time = pos_time + std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
    //构建新的component
    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < comp_pos[anchor_edge].size(); i++)
    {
        int pos = comp_pos[anchor_edge][i];
        for (auto iter = (*comp)[pos].edge3.begin(); iter != (*comp)[pos].edge3.end(); iter++)
        {
            
        /*for(int j=0;j< (*comp)[pos].edge3_id.size();j++)
        {
            int eid= (*comp)[pos].edge3_id[j];*/
           
            //int k = comp[comp_pos[anchor_edge][i]].k;
            auto start12 = std::chrono::high_resolution_clock::now();
            int eid = (*comp)[pos].edge.find(pair<int, int>(iter->first, iter->second))->second;
             //int eid = G.edge.find(pair<int, int>(iter->first, iter->second))->second;
            auto end12 = std::chrono::high_resolution_clock::now();
            insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end12 - start12).count();

            if (eid == anchor_edge) continue;
            //if (G.trussness[eid] < k || eid == anchor_edge||G.trussness[eid]> k + 1) continue;
            
            if (assigned[eid] == false)  //创建一个新的component
            {
                int k = G.trussness[eid];

                //auto start11 = std::chrono::high_resolution_clock::now();
                component comp;
                
              
                comp.resize(G.n + 1, G.trussness[eid]);
                

                queue<int> Q;
                //comp.k = k;
                //auto end11 = std::chrono::high_resolution_clock::now();
                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end11 - start11).count();


                assigned[eid] = true;
                Q.push(eid);

                while (Q.empty() == false)
                {
                    int id = Q.front();
                    Q.pop();

                    int x = G.edge2[id].first;
                    int y = G.edge2[id].second;

                    if (Marks::visited[id] != Marks::visited_mark)
                   {
                        Marks::visited[id] = Marks::visited_mark;
                       comp.add_edge(x, y, id);
                       //comp.edge3.push_back(pair<int, int>(x, y));
                      // auto start10 = std::chrono::high_resolution_clock::now();
                       comp.edge3.insert(pair<int, int>(x, y));
                       //auto end10 = std::chrono::high_resolution_clock::now();
                       //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                       comp.edge2.push_back(id);
                       //comp.edge3_id.push_back(id);
                   }


                    //if (comp.edge.find(pair<int, int>(x, y)) == comp.edge.end())
                    //{
                    //    comp.add_edge(x, y, id);
                    //    //comp.edge3.push_back(pair<int, int>(x, y));
                    //    comp.edge3.insert(pair<int, int>(x, y));
                    //    comp.edge2.push_back(id);
                    //}

                    //for (int j = 0; j < G.neighbor[x].size(); j++)
                    //{
                    //    int w = G.neighbor[x][j];
                    //    if (G.neighbor_hash[y].find(G.neighbor[x][j]) != G.neighbor_hash[y].end()) //找到公共邻居
                    //auto start10 = std::chrono::high_resolution_clock::now();
                    for (auto ite = G.common_neighbor[pair<int, int>(x, y)].begin(); ite != G.common_neighbor[pair<int, int>(x, y)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                         int w = *ite;
                        {
                            auto start13 = std::chrono::high_resolution_clock::now();
                            //存储trussness相同的边id ，并进行广度优先搜索
                            int eid1 = G.edge.find(pair<int, int>(x, w))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, w))->second;
                            auto end13 = std::chrono::high_resolution_clock::now();
                            insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end13 - start13).count();

                            // int eid1 =G.edge3[encode_pair(x,w)];
                            // int eid2 = G.edge3[encode_pair(y,w)];
                          /*  int eid1 = G.edge.find(pair<int, int>(x, G.neighbor[x][j]))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, G.neighbor[x][j]))->second;*/


                            //if (G.trussness[eid1] > k && G.trussness[eid2] > k)
                            //{
                            //    comp.hsup[id]++;//
                            //    continue;
                            //}
                            if (G.trussness[eid1] > k && Marks::visited[eid1]!= Marks::visited_mark)
                            {
                                Marks::visited[eid1] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(x, w, eid1);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time=insert_time+ std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();
                            }

                            if (G.trussness[eid2] > k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                Marks::visited[eid2] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(y, w, eid2);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                            }

                            if (G.trussness[eid1] < k && Marks::visited[eid1] != Marks::visited_mark)
                            {
                                Marks::visited[eid1] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(x, w, eid1);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                Marks::visited[eid2] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(y, w, eid2);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                                comp.edge2.push_back(eid2);
                            }

                            /*if (G.trussness[eid1] > k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            {
                                
                                comp.add_edge(x, w, eid1);
                            }

                            if (G.trussness[eid2] > k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            {
                              
                                comp.add_edge(y, w, eid2);
                            }

                            if (G.trussness[eid1] < k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            { 
                                comp.add_edge(x, w, eid1);
                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            {
                                comp.add_edge(y, w, eid2);
                                comp.edge2.push_back(eid2);
                            }*/

                            //if (assigned[eid1] == false && assigned[eid2] == false)//广度搜索component
                            //{

                            if (G.trussness[eid1] == k && assigned[eid1] == false)  //边trussness等于k
                            {
                                //hull_component.push_back(eid1);
                                Q.push(eid1);
                                assigned[eid1] = true;
                                //test[eid1]++;
                            }

                            if (G.trussness[eid2] == k && assigned[eid2] == false)
                            {
                                //hull_component.push_back(eid2);
                                Q.push(eid2);

                                assigned[eid2] = true;
                                //test[eid2]++;
                            }


                            //}

                        }
                    }
                    //auto end10 = std::chrono::high_resolution_clock::now();
                    //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();



                }
                res.push_back(cid);
                
                //new_comp[cid] = comp;
                new_comp[cid] = std::move(comp);
                //comp.clear();
               
                cid++;
            }


            Marks::visited_mark++;
        }
    }
    auto end2 = std::chrono::high_resolution_clock::now();
    cout << "component rebuild time: " << std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count() << endl;
    rebuild_time = rebuild_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();
    
    //搜集过期的component
    vector<bool> is_expired(cid + 10, false);

    auto start3 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < G.m + 1; i++)
    {
        pair<int, int> e = G.edge2[i];
        if (assigned[i] == true)
        {
            for (int j = 0; j < comp_pos[i].size(); j++)//遍历包含边i的component
            {
                //若该边在edge3中，则该component已过期
                if (is_expired[comp_pos[i][j]] == true) continue;
                 
                //if (std::find(expired.begin(), expired.end(), comp_pos[i][j]) == expired.end())
                {
                    
                    //if (std::find((*comp)[comp_pos[i][j]].edge3.begin(), (*comp)[comp_pos[i][j]].edge3.end(), e) != (*comp)[comp_pos[i][j]].edge3.end())
                    if((*comp)[comp_pos[i][j]].edge3.find(e)!=(*comp)[comp_pos[i][j]].edge3.end())
                    {
                        expired.push_back(comp_pos[i][j]);
                        is_expired[comp_pos[i][j]] = true;
                    }
                }
              
            }
        }
    }
   
   
    //anchor边所在的component即使没有followers也不能reuse
    for (int i = 0; i < comp_pos[anchor_edge].size(); i++)
    {
        if (is_expired[comp_pos[anchor_edge][i]] == true) continue;
        if (std::find(expired.begin(), expired.end(), comp_pos[anchor_edge][i]) == expired.end())
        {
            expired.push_back(comp_pos[anchor_edge][i]);
        }
    }
    auto end3 = std::chrono::high_resolution_clock::now();
    cout << "expire collecting time: " << std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count() << endl;
    expire_time = expire_time + std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count();
    //(*comp)[expired[0]].clear();
    //component co;
    //从component中删除已经过期的component
    //for (int i=0;i<expired.size();i++)
    //{
    //    //(*comp)[expired[i]] = co;
    //    (*comp)[expired[i]];
    //}
    auto start5 = std::chrono::high_resolution_clock::now();
    for (int id : expired) {
        (*comp).erase(id);  // 安全，key 不存在也不会报错
    }
    //将新的component加入
    auto end5 = std::chrono::high_resolution_clock::now();
    //cout << "expire collecting time: " << std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count() << endl;
    erase_time = erase_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();

   
    auto start6 = std::chrono::high_resolution_clock::now();
    (*comp).insert(new_comp.begin(), new_comp.end());
    auto end6 = std::chrono::high_resolution_clock::now();
    comp_insert_time = comp_insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();


   
  
    //将过期的component id从结果集中删除
    auto start4 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < collected_followers->size(); i++)
    {
        for (int j = 0; j < expired.size(); j++)
        {
            if ((*collected_followers)[i].find(expired[j]) != (*collected_followers)[i].end())
            {
                (*collected_followers)[i].erase(expired[j]);
            }
        }
        
    }
    auto end4 = std::chrono::high_resolution_clock::now();
    cout << "result delete time: " << std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count() << endl;
    res_del_time = res_del_time + std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();
    return res;

}

vector<int> component_reuse_update(Graph& G, int anchor_edge, std::unordered_map<int, vector<int>>& followers, std::unordered_map<int, component>* comp, vector<std::unordered_map<int, vector<int>>>* collected_followers)
{
    vector<int> res;  //返回要重新计算的component id
    if (anchor_edge == -1)//传入-1则为第一轮计算，没有reuse的结果
    {

        for (auto iter = (*comp).begin(); iter != (*comp).end(); iter++)
        {
            res.push_back(iter->first);
        }

        return res;
    }
    auto start7 = std::chrono::high_resolution_clock::now();
    Update_trussness(&G, anchor_edge, followers);
    vector<bool> assigned(G.m + 1, false);
    //vector<int> assigned[]
   // std::unordered_map<int, component> comp = find_component(G);
    std::unordered_map<int, component> new_comp;
    vector<int> expired;
    //存储边在几号component里
    vector<vector<int>> comp_pos(G.m + 10);//edge_id[x]
    auto end7 = std::chrono::high_resolution_clock::now();
    trussness_update_time = trussness_update_time + std::chrono::duration_cast<std::chrono::microseconds>(end7 - start7).count();

    auto start1 = std::chrono::high_resolution_clock::now();
    for (auto iter = (*comp).begin(); iter != (*comp).end(); iter++)
    {
        //int comp_id = iter->first;
        for (int i = 0; i<iter->second.edge2.size();i++ ) {

            //int u = it->first.first;
            //int v = it->first.second;
            int eid = iter->second.edge2[i];
            //if (eid == 0) cout << "compid:" << iter->first <<"comp.k" << iter->second.k<< endl;
            //auto start1 = std::chrono::high_resolution_clock::now();
            if (std::find(comp_pos[eid].begin(), comp_pos[eid].end(), iter->first) == comp_pos[eid].end())
            {
                comp_pos[eid].push_back(iter->first);
            }
            //auto end1 = std::chrono::high_resolution_clock::now();
            //pos_time = pos_time + std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
        }
    }
    auto end1 = std::chrono::high_resolution_clock::now();
    cout << "pos get time: " << std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count() << endl;
    pos_time = pos_time + std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
    //构建新的component
    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < comp_pos[anchor_edge].size(); i++)
    {
        int pos = comp_pos[anchor_edge][i];
        for (auto iter = (*comp)[pos].edge3.begin(); iter != (*comp)[pos].edge3.end(); iter++)
        {

            /*for(int j=0;j< (*comp)[pos].edge3_id.size();j++)
            {
                int eid= (*comp)[pos].edge3_id[j];*/

                //int k = comp[comp_pos[anchor_edge][i]].k;
            //auto start12 = std::chrono::high_resolution_clock::now();
            int eid = (*comp)[pos].edge.find(pair<int, int>(iter->first, iter->second))->second;
            //int eid = G.edge.find(pair<int, int>(iter->first, iter->second))->second;
            //auto end12 = std::chrono::high_resolution_clock::now();
            //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end12 - start12).count();

            if (eid == anchor_edge) continue;
            //if (G.trussness[eid] < k || eid == anchor_edge||G.trussness[eid]> k + 1) continue;

            if (assigned[eid] == false)  //创建一个新的component
            {
                int k = G.trussness[eid];

                //auto start11 = std::chrono::high_resolution_clock::now();
                component comp;


                comp.resize(G.n + 1, G.trussness[eid]);


                queue<int> Q;
                //comp.k = k;
                //auto end11 = std::chrono::high_resolution_clock::now();
                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end11 - start11).count();


                assigned[eid] = true;
                Q.push(eid);

                while (Q.empty() == false)
                {
                    int id = Q.front();
                    Q.pop();

                    int x = G.edge2[id].first;
                    int y = G.edge2[id].second;

                    if (Marks::visited[id] != Marks::visited_mark)
                    {
                        Marks::visited[id] = Marks::visited_mark;
                        comp.add_edge(x, y, id);
                        //comp.edge3.push_back(pair<int, int>(x, y));
                       // auto start10 = std::chrono::high_resolution_clock::now();
                        comp.edge3.insert(pair<int, int>(x, y));
                        //auto end10 = std::chrono::high_resolution_clock::now();
                        //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                        comp.edge2.push_back(id);
                        //comp.edge3_id.push_back(id);
                    }


                    //if (comp.edge.find(pair<int, int>(x, y)) == comp.edge.end())
                    //{
                    //    comp.add_edge(x, y, id);
                    //    //comp.edge3.push_back(pair<int, int>(x, y));
                    //    comp.edge3.insert(pair<int, int>(x, y));
                    //    comp.edge2.push_back(id);
                    //}

                    //for (int j = 0; j < G.neighbor[x].size(); j++)
                    //{
                    //    int w = G.neighbor[x][j];
                    //    if (G.neighbor_hash[y].find(G.neighbor[x][j]) != G.neighbor_hash[y].end()) //找到公共邻居
                    //auto start10 = std::chrono::high_resolution_clock::now();
                    for (auto ite = G.common_neighbor[pair<int, int>(x, y)].begin(); ite != G.common_neighbor[pair<int, int>(x, y)].end(); ite++)   //将包含anchor的三角形的边按树结构分类
                    {
                        int w = *ite;
                        {
                           // auto start13 = std::chrono::high_resolution_clock::now();
                            //存储trussness相同的边id ，并进行广度优先搜索
                            int eid1 = G.edge.find(pair<int, int>(x, w))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, w))->second;
                            //auto end13 = std::chrono::high_resolution_clock::now();
                            //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end13 - start13).count();

                            // int eid1 =G.edge3[encode_pair(x,w)];
                            // int eid2 = G.edge3[encode_pair(y,w)];
                          /*  int eid1 = G.edge.find(pair<int, int>(x, G.neighbor[x][j]))->second;
                            int eid2 = G.edge.find(pair<int, int>(y, G.neighbor[x][j]))->second;*/


                            //if (G.trussness[eid1] > k && G.trussness[eid2] > k)
                            //{
                            //    comp.hsup[id]++;//
                            //    continue;
                            //}
                            if (G.trussness[eid1] > k && Marks::visited[eid1] != Marks::visited_mark)
                            {
                                Marks::visited[eid1] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(x, w, eid1);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time=insert_time+ std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();
                            }

                            if (G.trussness[eid2] > k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                Marks::visited[eid2] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(y, w, eid2);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                            }

                            if (G.trussness[eid1] < k && Marks::visited[eid1] != Marks::visited_mark)
                            {
                                Marks::visited[eid1] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(x, w, eid1);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && Marks::visited[eid2] != Marks::visited_mark)
                            {
                                Marks::visited[eid2] = Marks::visited_mark;
                                //auto start10 = std::chrono::high_resolution_clock::now();
                                comp.add_edge(y, w, eid2);
                                //auto end10 = std::chrono::high_resolution_clock::now();
                                //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();

                                comp.edge2.push_back(eid2);
                            }

                            /*if (G.trussness[eid1] > k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            {

                                comp.add_edge(x, w, eid1);
                            }

                            if (G.trussness[eid2] > k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            {

                                comp.add_edge(y, w, eid2);
                            }

                            if (G.trussness[eid1] < k && comp.edge.find(pair<int, int>(x, w)) == comp.edge.end())
                            {
                                comp.add_edge(x, w, eid1);
                                comp.edge2.push_back(eid1);
                            }

                            if (G.trussness[eid2] < k && comp.edge.find(pair<int, int>(y, w)) == comp.edge.end())
                            {
                                comp.add_edge(y, w, eid2);
                                comp.edge2.push_back(eid2);
                            }*/

                            //if (assigned[eid1] == false && assigned[eid2] == false)//广度搜索component
                            //{

                            if (G.trussness[eid1] == k && assigned[eid1] == false)  //边trussness等于k
                            {
                                //hull_component.push_back(eid1);
                                Q.push(eid1);
                                assigned[eid1] = true;
                                //test[eid1]++;
                            }

                            if (G.trussness[eid2] == k && assigned[eid2] == false)
                            {
                                //hull_component.push_back(eid2);
                                Q.push(eid2);

                                assigned[eid2] = true;
                                //test[eid2]++;
                            }


                            //}

                        }
                    }
                    //auto end10 = std::chrono::high_resolution_clock::now();
                    //insert_time = insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end10 - start10).count();



                }
                res.push_back(cid);

                //new_comp[cid] = comp;
                new_comp[cid] = std::move(comp);
                //comp.clear();

                cid++;
            }


            Marks::visited_mark++;
        }
    }
    auto end2 = std::chrono::high_resolution_clock::now();
    cout << "component rebuild time: " << std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count() << endl;
    rebuild_time = rebuild_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    //搜集过期的component
    vector<bool> is_expired(cid + 10, false);

    auto start3 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < G.m + 1; i++)
    {
        pair<int, int> e = G.edge2[i];
        if (assigned[i] == true)
        {
            for (int j = 0; j < comp_pos[i].size(); j++)//遍历包含边i的component
            {
                //若该边在edge3中，则该component已过期
                if (is_expired[comp_pos[i][j]] == true) continue;

                //if (std::find(expired.begin(), expired.end(), comp_pos[i][j]) == expired.end())
                {

                    //if (std::find((*comp)[comp_pos[i][j]].edge3.begin(), (*comp)[comp_pos[i][j]].edge3.end(), e) != (*comp)[comp_pos[i][j]].edge3.end())
                    if ((*comp)[comp_pos[i][j]].edge3.find(e) != (*comp)[comp_pos[i][j]].edge3.end())
                    {
                        expired.push_back(comp_pos[i][j]);
                        is_expired[comp_pos[i][j]] = true;
                    }
                }

            }
        }
    }


    //anchor边所在的component即使没有followers也不能reuse
    for (int i = 0; i < comp_pos[anchor_edge].size(); i++)
    {
        if (is_expired[comp_pos[anchor_edge][i]] == true) continue;
        if (std::find(expired.begin(), expired.end(), comp_pos[anchor_edge][i]) == expired.end())
        {
            expired.push_back(comp_pos[anchor_edge][i]);
        }
    }
    auto end3 = std::chrono::high_resolution_clock::now();
    cout << "expire collecting time: " << std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count() << endl;
    expire_time = expire_time + std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count();
    //(*comp)[expired[0]].clear();
    //component co;
    //从component中删除已经过期的component
    //for (int i=0;i<expired.size();i++)
    //{
    //    //(*comp)[expired[i]] = co;
    //    (*comp)[expired[i]];
    //}
    auto start5 = std::chrono::high_resolution_clock::now();
    for (int id : expired) {
        (*comp).erase(id);  // 安全，key 不存在也不会报错
    }
    //将新的component加入
    auto end5 = std::chrono::high_resolution_clock::now();
    //cout << "expire collecting time: " << std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count() << endl;
    erase_time = erase_time + std::chrono::duration_cast<std::chrono::microseconds>(end5 - start5).count();


    auto start6 = std::chrono::high_resolution_clock::now();
    (*comp).insert(new_comp.begin(), new_comp.end());
    auto end6 = std::chrono::high_resolution_clock::now();
    comp_insert_time = comp_insert_time + std::chrono::duration_cast<std::chrono::microseconds>(end6 - start6).count();




    //将过期的component id从结果集中删除
    auto start4 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < collected_followers->size(); i++)
    {
        for (int j = 0; j < expired.size(); j++)
        {
            if ((*collected_followers)[i].find(expired[j]) != (*collected_followers)[i].end())
            {
                (*collected_followers)[i].erase(expired[j]);
            }
        }

    }
    auto end4 = std::chrono::high_resolution_clock::now();
    cout << "result delete time: " << std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count() << endl;
    res_del_time = res_del_time + std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();
    cout << "recompute component size this round" << res.size() << endl;

    cout << "recomputed partitions size:" << res.size() << endl;
    recompute = recompute + res.size();
    unordered_set<int> fuck;
    for (int i = 0; i < res.size(); i++)
    {
        for (int j = 0; j < (*comp)[res[i]].edge2.size(); j++)
        {
            fuck.insert((*comp)[res[i]].edge2[j]);
        }
        //recompute_edges = recompute_edges + (*comp)[res[i]].edge2.size();
    }
    recompute_edges = recompute_edges + fuck.size();
    return res;

}


struct Task {
    int i;
    int j;
};

// Optional diagnostics from the most recent PGAS greedy round.
//
// top_candidates stores globally ranked non-anchor edges and their
// incumbent-conditioned one-edge follower counts. candidate_capacity is a
// work/memory bound only; it never constrains how many candidates a later
// budget-driven exchange may select jointly.
struct PGASScoredCandidate {
    int edge = -1;
    int marginal_gain = 0;
    // Sorted deterministic sample of the actual incumbent-conditioned
    // followers found by PGAS. It is proposal metadata only; downstream
    // acceptance still uses the exact full-graph objective.
    std::vector<int> follower_sample;
};

struct PGASRoundDiagnostics {
    std::size_t candidate_capacity = 512;
    std::size_t follower_sample_capacity = 64;
    std::vector<PGASScoredCandidate> top_candidates;
    std::vector<int> selected_edges;
    std::vector<int> selected_marginal_gains;
};

vector<int> PGAS_right(
    Graph& G,
    int b,
    int thread_number,
    const vector<int>& initial_anchors = {},
    PGASRoundDiagnostics* diagnostics = nullptr)   //BL+T+U+P
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    vector<char> initial_anchor_mask(G.m, 0);
    for (int edge : initial_anchors)
    {
        if (edge >= 0 && edge < G.m && !initial_anchor_mask[edge])
        {
            initial_anchor_mask[edge] = 1;
            res.push_back(edge);
        }
    }

    // Materialize the exact graph state induced by the joint seed set.
    // Seeds are never peeled; other edges begin at conditioned trussness.
    if (!res.empty())
    {
        const vector<int> conditioned_trussness = G.computetruss(res);
        int conditioned_max = 2;
        for (int edge = 0; edge < G.m; ++edge)
        {
            if (!initial_anchor_mask[edge])
                conditioned_max = std::max(
                    conditioned_max, conditioned_trussness[edge]);
        }
        G.Truss_Table.assign(
            std::max<std::size_t>(G.Truss_Table.size(),
                static_cast<std::size_t>(conditioned_max + 3)), {});
        for (int edge = 0; edge < G.m; ++edge)
        {
            if (initial_anchor_mask[edge])
            {
                G.trussness[edge] = INF;
                G.sup[edge] = INF;
            }
            else
            {
                G.trussness[edge] = conditioned_trussness[edge];
                G.Truss_Table[G.trussness[edge]].push_back(edge);
            }
        }
        G.maxTrussness = conditioned_max;
    }
    b = std::max(0, b - static_cast<int>(res.size()));
    //TreeNode rootnode; 
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    for (int edge : res) ifanchored[edge] = true;
    vector<int> recompute_comp;  //存放可以reuse的component

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers  <component编号，该component中的followers集合>>
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);

    Marks::init(G.m + 10);
    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);
    for (int edge : res)
    {
        hull_pair[edge].first = INF;
        hull_pair[edge].second = INF;
    }
    std::unordered_map<int, component> comp = find_component(G);


    auto end = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;
    recompute_comp = component_reuse(G, -1, collected_followers[0], &comp, &collected_followers);


    cout << "component size: " << recompute_comp.size() << endl;
   
  
    //omp_set_nested(1);
    //omp_set_num_threads(thread_number);

    while (b > 0)
    {


        // cout << b << endl;ds
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;
        long long follower_time_round = 0;

        auto start200 = std::chrono::high_resolution_clock::now();

        vector<Task> tasks;
        tasks.reserve(1000000000);     // 预留空间避免扩容


        for (int i = 0; i < recompute_comp.size(); i++) {
            auto& vec = comp[recompute_comp[i]].edge2;
            for (int j = 0; j < vec.size(); j++)
                tasks.push_back({ i, j });
        }

       
#pragma omp parallel num_threads(thread_number)
        {
            // 每个线程只初始化一次
            static thread_local bool marks_inited = false;
            if (!marks_inited) {
                Marks::init(G.m + 10);
                marks_inited = true;
                a++;
            }

            #pragma omp for schedule(dynamic)
            for (int t = 0; t < tasks.size(); t++) {
                int i = tasks[t].i;
                int j = tasks[t].j;

                int anchor_edge = comp[recompute_comp[i]].edge2[j];
                if (G.trussness[anchor_edge] == 2)
                    continue;

                auto followers = Get_Followers_With_Triangle_Path_para(G, anchor_edge, hull_pair, max_layer, comp[recompute_comp[i]] );

             

#pragma omp critical
                {
                    for (auto& kv : followers) {
                        collected_followers[anchor_edge][recompute_comp[i]] = kv.second;
                    }
                   
                }
            }
        }

       
        //for (auto& kv : comp) {

        //    int cid = kv.first;          // 组件 id
        //    component c = kv.second;
        //    // 遍历边
        //    for (auto& e : c.edge) {
        //        if (e.second == 0) cout << cid << endl;
        //    }
        //}

        // Find the PGAS winner. When requested, retain a bounded global
        // ranking from the same scan so downstream exact exchange search is
        // not restricted to the single greedy winner.
        std::priority_queue<
            std::pair<int, int>,
            std::vector<std::pair<int, int>>,
            std::greater<std::pair<int, int>>> diagnostic_top;

        for (int i = 0; i < collected_followers.size(); i++)
        {
            int current_count = 0;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {

                current_count = current_count + iter->second.size();
            }

            if (current_count > max)
            {
                select = i;
                max = current_count;
                //selected_followers.clear();
                selected_followers = collected_followers[i];
            }

            if (diagnostics != nullptr &&
                diagnostics->candidate_capacity > 0 &&
                !ifanchored[i] &&
                current_count > 0)
            {
                // (gain, -edge) makes a larger edge ID the weaker item on
                // equal gain, matching PGAS's deterministic low-ID tie rule.
                const std::pair<int, int> candidate{
                    current_count, -i};
                if (diagnostic_top.size() <
                    diagnostics->candidate_capacity)
                {
                    diagnostic_top.push(candidate);
                }
                else if (candidate > diagnostic_top.top())
                {
                    diagnostic_top.pop();
                    diagnostic_top.push(candidate);
                }
            }
        }

        if (diagnostics != nullptr)
        {
            diagnostics->top_candidates.clear();
            diagnostics->top_candidates.reserve(
                diagnostic_top.size());
            while (!diagnostic_top.empty())
            {
                diagnostics->top_candidates.push_back(
                    PGASScoredCandidate{
                        -diagnostic_top.top().second,
                        diagnostic_top.top().first});
                diagnostic_top.pop();
            }
            std::sort(
                diagnostics->top_candidates.begin(),
                diagnostics->top_candidates.end(),
                [](const PGASScoredCandidate& lhs,
                   const PGASScoredCandidate& rhs)
                {
                    if (lhs.marginal_gain != rhs.marginal_gain)
                        return lhs.marginal_gain >
                               rhs.marginal_gain;
                    return lhs.edge < rhs.edge;
                });

            auto diagnostic_hash = [](std::uint64_t value)
            {
                value += 0x9e3779b97f4a7c15ULL;
                value =
                    (value ^ (value >> 30)) *
                    0xbf58476d1ce4e5b9ULL;
                value =
                    (value ^ (value >> 27)) *
                    0x94d049bb133111ebULL;
                return value ^ (value >> 31);
            };
            for (PGASScoredCandidate& candidate :
                 diagnostics->top_candidates)
            {
                std::priority_queue<
                    std::pair<std::uint64_t, int>> sample;
                for (const auto& partition_followers :
                     collected_followers[candidate.edge])
                {
                    for (int follower :
                         partition_followers.second)
                    {
                        const std::pair<std::uint64_t, int> item{
                            diagnostic_hash(
                                static_cast<std::uint32_t>(
                                    follower)),
                            follower};
                        if (sample.size() <
                            diagnostics
                                ->follower_sample_capacity)
                        {
                            sample.push(item);
                        }
                        else if (item < sample.top())
                        {
                            sample.pop();
                            sample.push(item);
                        }
                    }
                }
                candidate.follower_sample.reserve(sample.size());
                while (!sample.empty())
                {
                    candidate.follower_sample.push_back(
                        sample.top().second);
                    sample.pop();
                }
                std::sort(
                    candidate.follower_sample.begin(),
                    candidate.follower_sample.end());
                candidate.follower_sample.erase(
                    std::unique(
                        candidate.follower_sample.begin(),
                        candidate.follower_sample.end()),
                    candidate.follower_sample.end());
            }
        }

        auto end200 = std::chrono::high_resolution_clock::now();
        cout << " parllel part time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count() << endl;
        para_time = para_time + std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count();

        cout << endl;
        if (select == -1) break;  //每条边都没有followers，直接返回

        if (diagnostics != nullptr)
        {
            diagnostics->selected_edges.push_back(select);
            diagnostics->selected_marginal_gains.push_back(max);
        }

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;
        cout << " followers computation time this round:" << follower_time_round << endl;

        /*     int follower_maxtrussness = 0;
             int anchor_trussness = G.trussness[select];
             for (auto it= collected_followers[select].begin(); it != collected_followers[select].end(); it++)
             {
                 if (follower_maxtrussness < G.trussness[it->second[0]])
                 {
                     follower_maxtrussness = G.trussness[it->second[0]];
                 }
             }
             follower_maxtrussness = follower_maxtrussness + 1;*/

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());
      

        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;
        recompute_comp = component_reuse_update(G, select, collected_followers[select], &comp, &collected_followers);
        cout << "recompute_comp size: " << recompute_comp.size() << endl;
        auto end2 = std::chrono::high_resolution_clock::now();

        cout << "reuse time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count() << endl;
        reuse_time = reuse_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

        auto start100 = std::chrono::high_resolution_clock::now();
#pragma omp parallel num_threads(thread_number)
        {
        #pragma omp for schedule(dynamic)
            for (int i = 0; i < recompute_comp.size(); i++)
            {
                maintain_comp_hull_pair(comp[recompute_comp[i]], G, &max_layer, &hull_pair);
            }
        }
        //vector<pair<int,int>> hull_pair_buffer = get_hull_pair(G, &max_layer);
        //Marks::print_marks();
        //Marks::reset(50000000);
        /*for (int i = 0; i < G.m; i++)
        {
            if (hull_pair_buffer[i].first != hull_pair[i].first)
            {
                cout << "error1: " << i << endl;
            }

            if (hull_pair_buffer[i].first== hull_pair[i].first)
            {
                if (hull_pair_buffer[i].second != hull_pair[i].second)
                {
                    cout << "error2: " << i << endl;
                }
            }
        }*/

        //maintain_hull_pair(G, &max_layer, anchor_trussness, follower_maxtrussness,&hull_pair);
        auto end100 = std::chrono::high_resolution_clock::now();
        hullpair_time = hullpair_time + std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count();
        cout << "hull pair this round:" << std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count()<< endl;

        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }










    }


   


    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;

    


    //cout << "maximal route size: " << maximal_route_size << endl;

    //cout << "minmal_route_size: " << minmal_route_size << endl;

    //cout << "sum of size: " << sum_size << endl;


    //maximal_route_size = 0;

    //minmal_route_size = INF;
       //a
    //sum_size = 0;
    cout << "followers computation total time:" << followers_time << endl;
    cout << "shrink time:" << shrink_time << endl;
    cout << "mmap time:" << mmap_time << endl;
    cout << "nummap time:" << nummap_time << endl;
    cout << "BFS time: " << BFS_time << endl;
    cout << "support time:  " << support_time << endl;
    cout << "Tri clear time" << Tri_clear_time << endl;
    cout << "hull-pair time: " << hullpair_time << endl;
    cout << "suv clear time time: " << suv_clear_time << endl;
    cout << "reuse time: " << reuse_time << endl;
    cout << "classified_edges_time" << collect_time << endl;
    cout << "para time: " << para_time<< endl;
    

    cout << endl;
    cout << "rebuild_time" << rebuild_time <<endl;
    cout << "pos_time" << pos_time <<endl;
    cout << "res_del_time" << res_del_time << endl;
    cout << "expire_time" << expire_time << endl;
    cout << "insert_time" << insert_time << endl;
    cout << "comp insert_time" << comp_insert_time << endl;
    cout << "erase_time" << erase_time << endl;
    cout << "trussness update time" << trussness_update_time << endl;
    cout << a << endl;
       
     
    cout << "recompute comp number" << recompute << endl;
    cout << "recompute tasks" << recompute_edges << endl;
    return res;
}

vector<int> PGAS(Graph& G, int b, int thread_number)   //BL+T+U+P
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    //TreeNode rootnode; 
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<int> recompute_comp;  //存放可以reuse的component

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers  <component编号，该component中的followers集合>>
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);

    Marks::init(G.m + 10);
    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);
    std::unordered_map<int, component> comp = find_component(G);


    auto end = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;
    recompute_comp = component_reuse(G, -1, collected_followers[0], &comp, &collected_followers);


    cout << "component size: " << recompute_comp.size() << endl;

    //omp_set_nested(1);
    //omp_set_num_threads(thread_number);

    while (b > 0)
    {


        // cout << b << endl;ds
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;
        long long follower_time_round = 0;

        auto start200 = std::chrono::high_resolution_clock::now();

#pragma omp parallel num_threads(thread_number)
        {
            static thread_local bool marks_inited = false;
            if (!marks_inited) {
                Marks::init(G.m + 10);
                marks_inited = true;
                a++;
            }
#pragma omp for schedule(dynamic) 
            for (int i = 0; i < recompute_comp.size(); i++)
            {
                //if (b != 100) cout << "recomputed edges size:" << comp[recompute_comp[i]].edge2.size() << endl;
                for (int j = 0; j < comp[recompute_comp[i]].edge2.size(); j++)
                {

                    int anchor_edge = comp[recompute_comp[i]].edge2[j];
                    std::unordered_map<int, vector<int>> followers;
                    if (G.trussness[anchor_edge] == 2) continue;
                    //auto start99 = std::chrono::high_resolution_clock::now();
                    followers = Get_Followers_With_Triangle_Path_para(G, anchor_edge, hull_pair, max_layer, comp[recompute_comp[i]]);
                    //a++;
                   // auto end99 = std::chrono::high_resolution_clock::now();
                    //followers_time = followers_time + std::chrono::duration_cast<std::chrono::microseconds>(end99 - start99).count();

                    //follower_time_round = follower_time_round + std::chrono::duration_cast<std::chrono::microseconds>(end99 - start99).count();


                    //auto iter = followers;
#pragma omp critical
                    {
                       
                        //std::cout << omp_get_thread_num() << "proccessing anchor: " << anchor_edge << endl;
                        for (auto it = followers.begin(); it != followers.end(); it++)
                        {
                            //if (it->second.size() > 0)  cout << it->second.size() << endl;

                            collected_followers[anchor_edge][recompute_comp[i]] = it->second;
                        }
                    }


                }

                if (i % 10000 == 0) cout << i << " " << std::flush;
                if (i % 100000 == 0) cout << endl;

            }
        }


        //找最大值

        for (int i = 0; i < collected_followers.size(); i++)
        {
            int current_count = 0;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {

                current_count = current_count + iter->second.size();
            }

            if (current_count > max)
            {
                select = i;
                max = current_count;
                //selected_followers.clear();
                selected_followers = collected_followers[i];
            }

        }


        auto end200 = std::chrono::high_resolution_clock::now();
        cout << " parllel part time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count() << endl;
        para_time = para_time + std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count();

        cout << endl;
        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;
        cout << " followers computation time this round:" << follower_time_round << endl;

        /*     int follower_maxtrussness = 0;
             int anchor_trussness = G.trussness[select];
             for (auto it= collected_followers[select].begin(); it != collected_followers[select].end(); it++)
             {
                 if (follower_maxtrussness < G.trussness[it->second[0]])
                 {
                     follower_maxtrussness = G.trussness[it->second[0]];
                 }
             }
             follower_maxtrussness = follower_maxtrussness + 1;*/

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;
        recompute_comp = component_reuse(G, select, collected_followers[select], &comp, &collected_followers);
        cout << "recompute_comp size: " << recompute_comp.size() << endl;
        auto end2 = std::chrono::high_resolution_clock::now();

        cout << "reuse time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count() << endl;
        reuse_time = reuse_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

        auto start100 = std::chrono::high_resolution_clock::now();
#pragma omp parallel
        {
#pragma omp for schedule(dynamic)
            for (int i = 0; i < recompute_comp.size(); i++)
            {
                maintain_comp_hull_pair(comp[recompute_comp[i]], G, &max_layer, &hull_pair);
            }
        }
        //vector<pair<int,int>> hull_pair_buffer = get_hull_pair(G, &max_layer);
        //Marks::print_marks();
        //Marks::reset(50000000);
        /*for (int i = 0; i < G.m; i++)
        {
            if (hull_pair_buffer[i].first != hull_pair[i].first)
            {
                cout << "error1: " << i << endl;
            }

            if (hull_pair_buffer[i].first== hull_pair[i].first)
            {
                if (hull_pair_buffer[i].second != hull_pair[i].second)
                {
                    cout << "error2: " << i << endl;
                }
            }
        }*/

        //maintain_hull_pair(G, &max_layer, anchor_trussness, follower_maxtrussness,&hull_pair);
        auto end100 = std::chrono::high_resolution_clock::now();
        hullpair_time = hullpair_time + std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count();
        cout << "hull pair this round:" << std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count() << endl;

        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }










    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << gain << endl;




    //cout << "maximal route size: " << maximal_route_size << endl;

    //cout << "minmal_route_size: " << minmal_route_size << endl;

    //cout << "sum of size: " << sum_size << endl;


    //maximal_route_size = 0;

    //minmal_route_size = INF;

    //sum_size = 0;
    cout << "followers computation total time:" << followers_time << endl;
    cout << "shrink time:" << shrink_time << endl;
    cout << "mmap time:" << mmap_time << endl;
    cout << "nummap time:" << nummap_time << endl;
    cout << "BFS time: " << BFS_time << endl;
    cout << "support time:  " << support_time << endl;
    cout << "Tri clear time" << Tri_clear_time << endl;
    cout << "hull-pair time: " << hullpair_time << endl;
    cout << "suv clear time time: " << suv_clear_time << endl;
    cout << "reuse time: " << reuse_time << endl;
    cout << "para time: " << para_time << endl;

    cout << endl;
    cout << "rebuild_time" << rebuild_time << endl;
    cout << "pos_time" << pos_time << endl;
    cout << "res_del_time" << res_del_time << endl;
    cout << "expire_time" << expire_time << endl;
    cout << "insert_time" << insert_time << endl;
    cout << a << endl;

    return res;
}

pair<int,vector<int>> AKT(Graph G, int b,int k,int thread_number)   //AKT变体算法
{
    auto s = std::chrono::high_resolution_clock::now();
    auto t = 0;
    auto start = std::chrono::high_resolution_clock::now();

    vector<int> followersres;
    vector<int> res;
    //TreeNode rootnode; 
    int max_layer = 0;
    int trussness_gain = 0;
    vector<bool> ifanchored(G.m, false);//记录已经anchor的边，不再计算
    vector<int> recompute_comp;  //存放可以reuse的component

    vector<std::unordered_map<int, vector<int>>> collected_followers(G.m);  //存放followers  <component编号，该component中的followers集合>>
    vector<int> number(G.m, 0);  //存放对应的followers数量
    vector<bool> ifcomputed(G.m, false);

    Marks::init(G.m + 10);
    vector<pair<int, int>> hull_pair;
    hull_pair = get_hull_pair(G, &max_layer);
    std::unordered_map<int, component> comp = find_component(G);


    auto end = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;
    recompute_comp = component_reuse(G, -1, collected_followers[0], &comp, &collected_followers);


    cout << "component size: " << recompute_comp.size() << endl;


    //omp_set_nested(1);
    //omp_set_num_threads(thread_number);

    while (b > 0)
    {


        // cout << b << endl;ds
        int avoid = 0;
        int max = 0;
        int select = -1;
        std::unordered_map<int, vector<int>> selected_followers;
        long long follower_time_round = 0;

        auto start200 = std::chrono::high_resolution_clock::now();

        vector<Task> tasks;
        tasks.reserve(1000000000);     // 预留空间避免扩容


        for (int i = 0; i < recompute_comp.size(); i++) {
            auto& vec = comp[recompute_comp[i]].edge2;
            for (int j = 0; j < vec.size(); j++)
                tasks.push_back({ i, j });
        }


#pragma omp parallel num_threads(thread_number)
        {
            // 每个线程只初始化一次
            static thread_local bool marks_inited = false;
            if (!marks_inited) {
                Marks::init(G.m + 10);
                marks_inited = true;
                a++;
            }

#pragma omp for schedule(dynamic)
            for (int t = 0; t < tasks.size(); t++) {
                int i = tasks[t].i;
                int j = tasks[t].j;

                int anchor_edge = comp[recompute_comp[i]].edge2[j];
                if (G.trussness[anchor_edge] == 2)
                    continue;

                auto followers = Get_Followers_With_Triangle_Path_para(G, anchor_edge, hull_pair, max_layer, comp[recompute_comp[i]]);



#pragma omp critical
                {
                    for (auto& kv : followers) {
                        collected_followers[anchor_edge][recompute_comp[i]] = kv.second;
                    }

                }
            }
        }


        //for (auto& kv : comp) {

        //    int cid = kv.first;          // 组件 id
        //    component c = kv.second;
        //    // 遍历边
        //    for (auto& e : c.edge) {
        //        if (e.second == 0) cout << cid << endl;
        //    }
        //}

        //找最大值

        for (int i = 0; i < collected_followers.size(); i++)
        {
            int current_count = 0;
            for (auto iter = collected_followers[i].begin(); iter != collected_followers[i].end(); iter++)
            {
                if (G.trussness[iter->second[0]] == k - 1)
                {
                    current_count = current_count + iter->second.size();
                }
               
            }

            if (current_count > max)
            {
                select = i;
                max = current_count;
                selected_followers = collected_followers[i];
            }

        }

        auto end200 = std::chrono::high_resolution_clock::now();
        cout << " parllel part time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count() << endl;
        para_time = para_time + std::chrono::duration_cast<std::chrono::microseconds>(end200 - start200).count();

        cout << endl;
        if (select == -1) break;  //每条边都没有followers，直接返回

        trussness_gain = trussness_gain + max;
        cout << select << endl;
        cout << "max" << max << endl;
        cout << "trussness gain" << trussness_gain << endl;
        cout << " followers computation time this round:" << follower_time_round << endl;

        /*     int follower_maxtrussness = 0;
             int anchor_trussness = G.trussness[select];
             for (auto it= collected_followers[select].begin(); it != collected_followers[select].end(); it++)
             {
                 if (follower_maxtrussness < G.trussness[it->second[0]])
                 {
                     follower_maxtrussness = G.trussness[it->second[0]];
                 }
             }
             follower_maxtrussness = follower_maxtrussness + 1;*/

        b--;

        res.push_back(select);
        for (auto iter = selected_followers.begin(); iter != selected_followers.end(); iter++)
            followersres.insert(followersres.end(), iter->second.begin(), iter->second.end());


        auto end = std::chrono::high_resolution_clock::now();

        cout << 100 - b << "  " << std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() << endl;

        if (b == 0) break;


        auto start2 = std::chrono::high_resolution_clock::now();
        ifanchored[select] = true;
        recompute_comp = component_reuse_update(G, select, collected_followers[select], &comp, &collected_followers);
        cout << "recompute_comp size: " << recompute_comp.size() << endl;
        auto end2 = std::chrono::high_resolution_clock::now();

        cout << "reuse time this round: " << std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count() << endl;
        reuse_time = reuse_time + std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

        auto start100 = std::chrono::high_resolution_clock::now();
#pragma omp parallel num_threads(thread_number)
        {
#pragma omp for schedule(dynamic)
            for (int i = 0; i < recompute_comp.size(); i++)
            {
                maintain_comp_hull_pair(comp[recompute_comp[i]], G, &max_layer, &hull_pair);
            }
        }
        //vector<pair<int,int>> hull_pair_buffer = get_hull_pair(G, &max_layer);
        //Marks::print_marks();
        //Marks::reset(50000000);
        /*for (int i = 0; i < G.m; i++)
        {
            if (hull_pair_buffer[i].first != hull_pair[i].first)
            {
                cout << "error1: " << i << endl;
            }

            if (hull_pair_buffer[i].first== hull_pair[i].first)
            {
                if (hull_pair_buffer[i].second != hull_pair[i].second)
                {
                    cout << "error2: " << i << endl;
                }
            }
        }*/

        //maintain_hull_pair(G, &max_layer, anchor_trussness, follower_maxtrussness,&hull_pair);
        auto end100 = std::chrono::high_resolution_clock::now();
        hullpair_time = hullpair_time + std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count();
        cout << "hull pair this round:" << std::chrono::duration_cast<std::chrono::microseconds>(end100 - start100).count() << endl;

        for (int i = 0; i < res.size(); i++)   //将已经anchor的hull pair 值设置为inifinity
        {
            hull_pair[res[i]].first = INF;
            hull_pair[res[i]].second = INF;
        }










    }





    int gain = 0;
    for (int i = 0; i < followersres.size(); i++)
    {
        if (ifanchored[followersres[i]] == false)
        {
            gain++;
        }
    }


    auto e = std::chrono::high_resolution_clock::now();

    cout << std::chrono::duration_cast<std::chrono::microseconds>(e - s).count() << endl;

    cout << "gain=" << gain << endl;




    //cout << "maximal route size: " << maximal_route_size << endl;

    //cout << "minmal_route_size: " << minmal_route_size << endl;

    //cout << "sum of size: " << sum_size << endl;


    //maximal_route_size = 0;

    //minmal_route_size = INF;
       //a
    //sum_size = 0;
    cout << "followers computation total time:" << followers_time << endl;
    cout << "shrink time:" << shrink_time << endl;
    cout << "mmap time:" << mmap_time << endl;
    cout << "nummap time:" << nummap_time << endl;
    cout << "BFS time: " << BFS_time << endl;
    cout << "support time:  " << support_time << endl;
    cout << "Tri clear time" << Tri_clear_time << endl;
    cout << "hull-pair time: " << hullpair_time << endl;
    cout << "suv clear time time: " << suv_clear_time << endl;
    cout << "reuse time: " << reuse_time << endl;
    cout << "classified_edges_time" << collect_time << endl;
    cout << "para time: " << para_time << endl;


    cout << endl;
    cout << "rebuild_time" << rebuild_time << endl;
    cout << "pos_time" << pos_time << endl;
    cout << "res_del_time" << res_del_time << endl;
    cout << "expire_time" << expire_time << endl;
    cout << "insert_time" << insert_time << endl;
    cout << "comp insert_time" << comp_insert_time << endl;
    cout << "erase_time" << erase_time << endl;
    cout << "trussness update time" << trussness_update_time << endl;
    cout << a << endl;


    /*cout << "recompute comp number" << recompute << endl;
    cout << "recompute tasks" << recompute_edges << endl;*/
    return pair<int,vector<int>>(gain,res);
}







#endif //TEST_ALGORITHMS_H

