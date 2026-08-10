//
// Created by 裘鸿波 on 2023/3/8.
//
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <vector>
#include <map>
#include <queue>
#include<iostream>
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
        // 使用标准库的哈希函数
        const std::size_t prime1 = 2654435761u; // 一个大质数
        const std::size_t prime2 = 2246822519u; // 另一个大质数
        std::size_t h1 = std::hash<T1>{}(p.first);
        std::size_t h2 = std::hash<T2>{}(p.second);
        return h1 * prime1 ^ h2 * prime2;
    }
};

// 自定义相等性比较函数
struct PairEqual {
    template <class T1, class T2>
    bool operator () (const std::pair<T1, T2>& lhs, const std::pair<T1, T2>& rhs) const {
        return lhs.first == rhs.first && lhs.second == rhs.second;
    }
};

inline uint64_t encode_pair(int u, int v) {
    return ((uint64_t)u << 32) | (uint32_t)v;
}
class Graph {
public:
    vector<vector<int>> neighbor;//指向vector的指针g 被指向的存储对应节点的邻居标号。存储的是节点编号     //节点标号从0开始，边标号从0开始
    unordered_map<pair<int, int>, int,PairHash,PairEqual> edge;//存储边的信息,pair<int int>为一条边的两个端点的标号，map中的另一个参数为边的标号,表示第几条边
    int n, m;  //最大顶点的标号为n，边的数量为m
    int maxsup;
    vector<int> sup, trussness;   //边的支持度和truss
    int maxTrussness;
    vector<vector<int>> Truss_Table;
    vector<pair<int, int>> edge2;//存储边  可以通过edge2[eid]的方式访问，每条边存储一次
    vector<std::unordered_set<int>> neighbor_hash;   //使用哈希表存储邻居，时间复杂度为o（1）
    //unordered_map<pair<int, int>, std::unordered_set<int>, PairHash, PairEqual> common_neighbor;
    unordered_map<pair<int, int>, vector<int>, PairHash, PairEqual> common_neighbor;
    int vertex_number;
    //unordered_map<uint64_t, int> edge3;
    

public:
    Graph() {    //构造函数，创建一个图
        //cout << "empty graph constructed" << endl;
        maxsup = 0;
        maxTrussness = 0;
        m = 0;
        n = 0;
    }

    void Init_Graph(char* data_set) // 初始化图中的所有数据  运行该函数后，public中的所有数据将被计算。用数据集初始化图
    {
        BuildGraph(data_set);   //计算neighbor   edge  edge2  n m;

        auto start_SLA = std::chrono::high_resolution_clock::now();
        sup_calculation();   //计算  maxsup  sup数组。
        
        caculation_Trussness();  //计算出 truss和 truss_table
        
       
         //cout << "trussness caculation time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;
         common();
         auto end_SLA = std::chrono::high_resolution_clock::now();
        cout << "init time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;
        //output_trusstable();

    }

    void Init_Graph2(char* data_set) // 初始化图中的所有数据  运行该函数后，public中的所有数据将被计算。用数据集初始化图
    {
        BuildGraph(data_set);   //计算neighbor   edge  edge2  n m;

        sup_calculation();   //计算  maxsup  sup数组。
        auto start_SLA = std::chrono::high_resolution_clock::now();
        caculation_Trussness();  //计算出 truss和 truss_table
        auto end_SLA = std::chrono::high_resolution_clock::now();

        //cout << "trussness caculation time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;
        //common();
        cout << "trussness caculation time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;

    }

    void Init_Graph(vector<pair<int, int>> edges) // 初始化图中的所有数据  运行该函数后，public中的所有数据将被计算。用数据集初始化图
    {
        BuildGraph(edges);   //计算neighbor   edge  edge2  n m;
        sup_calculation();   //计算  maxsup  sup数组。
        //auto start_SLA = std::chrono::high_resolution_clock::now();
        caculation_Trussness();  //计算出 truss和 truss_table
        //auto end_SLA = std::chrono::high_resolution_clock::now();
        common();
        //cout << "trussness caculation time:" << std::chrono::duration_cast<std::chrono::microseconds>(end_SLA - start_SLA).count() << endl;

        
    }



    void BuildGraph(vector<pair<int, int>> edges)   //用边初始化图
    {
        cout << "reading graph....." << endl;
        int f = 0;

        //计算最大顶点编号为n
        for (f = 0; f < edges.size(); f++)
        {
            int a = edges[f].first;
            int b = edges[f].second;
            if (a > n) n = a;
            if (b > n) n = b;   //n保存节点编号最大值
            ++m;
        }
        f = 0;
        neighbor.resize(n + 1);
        edge2.resize(m);
        neighbor_hash.resize(n + 1);
        m = 0;
        vertex_number = 0;
        //int eid = 0;
        vector<bool> exist(n + 1, false);


        for (f = 0; f < edges.size(); f++)
        {
            int a = edges[f].first;
            int b = edges[f].second;
            if (a == b) continue;  //忽略指向自己的边
            if (a < b)  //令a>b
            {
                int t = a;
                a = b;
                b = t;
            }
            if (edge.find(pair<int, int>(a, b)) == edge.end())  //这条边目前不存在，避免重边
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

                neighbor[a].push_back(b);  //将b作为a的邻居存储到a的邻居队列中
                neighbor[b].push_back(a);  //将a作为b的邻居存储到b的邻居队列中
                edge2[m] = pair<int, int>(a, b);
                edge[pair<int, int>(a, b)] = m;   //正反存两遍
                edge[pair<int, int>(b, a)] = m++;
            }
        }

        if (edge2.size() > m)//有些数据集的边会存储两次，导致edge2的size为m的两倍，会出现bug，这行将多余的部分删掉
        {
            edge2.erase(edge2.begin() + m, edge2.end());
        }


        trussness.resize(m);   //初始化truss集合
        sup.resize(m);     //初始化sup集合

        cout << "finishing reading!" << endl;
    }

    void BuildGraph(char* data_set)   //初始化图
    {
        cout << "reading graph....." << endl;
        FILE* f = fopen(data_set, "r");
        int a, b;
        vertex_number = 0;
        //计算最大顶点编号为n
        while (fscanf(f, "%d %d", &a, &b) != EOF) {
            if (a > n) n = a;
            if (b > n) n = b;   //n保存节点编号最大值
            ++m;
        }
        rewind(f);
        neighbor.resize(n + 1);

        neighbor_hash.resize(n + 1);
        edge2.resize(m);
        m = 0;
        //int eid = 0;

        vector<bool> exist(n + 1, false);

        while (fscanf(f, "%d %d", &a, &b) != EOF) {
            if (a == b) continue;  //忽略指向自己的边
            if (a < b)  //令a>b
            {
                int t = a;
                a = b;
                b = t;
            }
            if (edge.find(pair<int, int>(a, b)) == edge.end())  //这条边目前不存在，避免重边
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

                neighbor[a].push_back(b);  //将b作为a的邻居存储到a的邻居队列中
                neighbor[b].push_back(a);  //将a作为b的邻居存储到b的邻居队列中
                edge2[m] = pair<int, int>(a, b);
                //edge3[encode_pair(a, b)] =m;
                //edge3[encode_pair(b, a)]= m;
                edge[pair<int, int>(a, b)] = m;   //正反存两遍
                edge[pair<int, int>(b, a)] = m++;
            }
        }
        if (edge2.size() > m)//有些数据集的边会存储两次，导致edge2的size为m的两倍，会出现bug，这行将多余的部分删掉
        {
            edge2.erase(edge2.begin() + m, edge2.end());
        }


        trussness.resize(m);   //初始化truss集合
        sup.resize(m);     //初始化sup集合
        fclose(f);
        cout << "finishing reading!" << endl;
    }

    void sup_calculation()//计算图的支持度，并初始化support最大值  存于maxsup中
    {
        cout << "support is caculating!" << endl;
        for (int i = 0; i <= n; ++i)   //两层循环访问存储有邻居信息的数组  i 表示第几个节点 neighbor[i][j]表示第i个节点的邻居
        {

            for (int j = 0; j < neighbor[i].size(); ++j) {
                int w = neighbor[i][j];  //w表示i的一个邻居
                if (i > w)  //减少重复边遍历
                {
                    int eid = edge[pair<int, int>(i, w)];  //边(i,w)  eid保存边的标号
                    sup[eid] = 0; //将对应边的sup初始化为0
                    //degree(u)>degree(v)
                    int u = neighbor[i].size() > neighbor[w].size() ? i : w;  //比较g[i]与g[w]的规模，将size大的那个值赋给u
                    int v = neighbor[i].size() > neighbor[w].size() ? w : i;  //size小的赋值给  v  此步骤为了减少遍历时间，每次只遍历那个长度小的数组

                    for (int k = 0; k < neighbor[v].size(); ++k)  //寻找公共顶点
                    {
                        if (edge.find(pair<int, int>(u, neighbor[v][k])) != edge.end())
                            //找到公共顶点  g[v][k]表示点v的邻居，那么edge（v,g[v][k]）一定存在，若再找到edge(u,g[v][k])存在，那么g[v][k]就表示是公共点，找到一个三角形。
                            sup[eid]++;//增加对应的support值
                    }
                    if (sup[eid] > maxsup)
                        maxsup = sup[eid];
                }
            }
        }
        cout << "caculating finished!" << endl;
        //return maxsup;
    }

    vector<int> k_truss(int K)   //计算指定k的k-truss  存储边标号
    {
        queue<int> q;  //队列
        vector<int> res;  //结果集，存储结果编号。
        vector<bool> del(m, false);   //标记边是否被删掉，逻辑上删除
        vector<int> supbuffer;
        supbuffer = sup;
        for (int i = 0; i < m; ++i)    //初始化队列，将sup<k-2的边先插入队列
        {
            if (supbuffer[i] < K - 2)
                q.push(i);
        }
        while (q.empty() == false)  //队列不为空，迭代删除支持度不满足的点
        {
            int eid = q.front();  //记录队头元素id
            q.pop();     //出队
            if (del[eid] == true) continue;   //若该边已经被删除，则跳过本轮循环
            del[eid] = true;      //没被删除，则标记为被删除
            int x = edge2[eid].first;    //记录被删除的端点
            int y = edge2[eid].second;
            if (neighbor[x].size() < neighbor[y].size())   //比较两者度数，把邻居数量多的赋给x
            {
                int t = x;
                x = y;
                y = t;
            }
            for (int k = 0; k < neighbor[y].size(); ++k)   //遍历邻居节点寻找受影响的边，只有与被删边构成三角形的边支持度减1
            {
                int w = neighbor[y][k];  //w为y的一个邻居
                int e = edge[pair<int, int>(y, w)];  //e为edge（y,w）的编号，后面用于更新support
                if (del[e] == true) continue;
                if (edge.find(pair<int, int>(x, w)) != edge.end())  //若找到这样的xyw构成三角形 所以其他两边支持度减1
                {
                    e = edge[pair<int, int>(x, w)];
                    if (del[e] == true) continue;
                    supbuffer[e]--;
                    if (supbuffer[e] < K - 2)    //更新后发现support<k-2，则加入队列供下一轮删除
                        q.push(e);

                    e = edge[pair<int, int>(y, w)]; //更新另一条边的支持度
                    supbuffer[e]--;
                    if (supbuffer[e] < K - 2)
                        q.push(e);
                }
            }
        }
        for (int i = 0; i < m; ++i)
            if (del[i] == false)
                res.push_back(i);
        return res;
    }

    vector<int> computetruss(vector<int> anchored_edges)   //计算所有边的trussness，返回一个二维数组，存储有trussness信息 返回值： 如a[i][j]表示trussness为i的边的第j条边     用不断剥离不符合条件的边的方法
        //该函数计算trussness不会改变全局变量的值
    {
        //vector<vector<int>> Trussness_Table(maxsup + 3);

        vector<int> supbuffer;

        vector<int> truss(m);

        supbuffer = sup;

        vector<int>* bin = new vector<int>[maxsup + 1];   //bin为指向vector的指针，指针bin[i]指向的是支持度为i的边集合

        vector<std::unordered_set<int>> neig = neighbor_hash;

        for (int i = 0; i < m; ++i)
        {
            if (find(anchored_edges.begin(), anchored_edges.end(), i) == anchored_edges.end())
                bin[supbuffer[i]].push_back(i);
        }


        vector<bool> del(m, false);
        for (int i = 0; i <= maxsup; ++i) {
            for (int j = 0; j < bin[i].size(); ++j) {
                int eid = bin[i][j];      //从支持度最小的边开始访问
                if (del[eid] == true) continue;
                else {
                    truss[eid] = i + 2;
                    //Trussness_Table[i + 2].push_back(eid);

                }


                del[eid] = true;   //删除该条边
                int x = edge2[eid].first;
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size()) {
                    int t = x;
                    x = y;
                    y = t;
                }
                for (auto iter = neig[y].begin(); iter != neig[y].end(); ++iter)   //寻找与(x,y)构成三角形的边，将其支持度减1
                {
                    int w = *iter;
                    int e = edge[pair<int, int>(y, w)];
                    if (del[e] == true) continue;
                    if (neig[x].find(w) != neig[x].end())  //xyw构成三角形
                    {
                        e = edge[pair<int, int>(x, w)];
                        if (del[e] == true) continue;
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            if (find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())
                                bin[supbuffer[e]].push_back(e);
                        }
                        e = edge[pair<int, int>(y, w)];
                        if (supbuffer[e] > i) {
                            supbuffer[e]--;
                            if (find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())
                                bin[supbuffer[e]].push_back(e);
                        }
                    }
                }
                neig[x].erase(y);
                neig[y].erase(x);
            }

        }
        //cout << "caculating finished!" << endl;
        delete[] bin;
        //Truss_Table = Trussness_Table;
        return truss;
    }

    vector<vector<int>> computetrussness(vector<int> anchored_edges)   //计算所有边的trussness，返回一个二维数组，存储有trussness信息 返回值： 如a[i][j]表示trussness为i的边的第j条边     用不断剥离不符合条件的边的方法
        //该函数计算trussness不会改变全局变量的值
    {
        auto time = 0;
        queue<int> q;  //队列
        vector<int> res;  //结果集，存储结果编号。
        vector<bool> del(m, false);   //标记边是否被删掉，逻辑上删除
        vector<int> supbuffer;   //存储复制的sup的数据，而不是对原图的sup数据直接操作。


        int K = 2;
        supbuffer = sup;
        vector<int> truss(m + 1);
        vector<vector<int>> alltrussness(maxsup + 2);   //存储最终结果 trussness不会超过maxsup+2
        for (int l = K; l <= maxTrussness + 2; l++) {

            for (int i = 0; i < m; ++i)    //初始化队列，将sup<k-2的边先插入队列
            {
                if (supbuffer[i] < l - 2 && std::find(anchored_edges.begin(), anchored_edges.end(), i) == anchored_edges.end()) //不删除anchored edge.
                    q.push(i);
            }
            //auto start_SLA = std::chrono::high_resolution_clock::now();
            while (q.empty() == false)  //队列不为空，迭代删除支持度不满足的点
            {

                int eid = q.front();  //记录队头元素id
                q.pop();     //出队
                if (del[eid] == true) continue;//若该边已经被删除，则跳过本轮循环
                else {
                    //truss[eid]=l-1;
                    alltrussness[l - 1].push_back(eid);   // 若在该轮删除中被删，则该边的trussness为l-1
                    //cout<<l-1<<"   "<<eid<<endl;
                    del[eid] = true;      //没被删除，则标记为被删除
                }

                int x = edge2[eid].first;    //记录被删除的端点
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size())   //比较两者度数，把邻居数量多的赋给x
                {
                    int t = x;
                    x = y;
                    y = t;
                }

                for (int k = 0; k < neighbor[y].size(); ++k)   //遍历邻居节点寻找受影响的边，只有与被删边构成三角形的边支持度减1  该变量中的k为小写
                {
                    int w = neighbor[y][k];  //w为y的一个邻居
                    int e = edge[pair<int, int>(y, w)];  //e为edge（y,w）的编号，后面用于更新support
                    if (del[e] == true) continue;
                    if (edge.find(pair<int, int>(x, w)) != edge.end())  //若找到这样的xyw构成三角形 所以其他两边支持度减1
                    {
                        e = edge[pair<int, int>(x, w)];
                        if (del[e] == true) continue;
                        supbuffer[e]--;
                        if (supbuffer[e] < l - 2 && std::find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())    //更新后发现support<k-2，则加入队列供下一轮删除
                            q.push(e);

                        e = edge[pair<int, int>(y, w)]; //更新另一条边的支持度
                        supbuffer[e]--;
                        if (supbuffer[e] < l - 2 && std::find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())
                            q.push(e);
                    }
                }


            }    //一轮删除结束



        }
        //  cout << time << endl;
        return alltrussness;
    }

    void caculation_Trussness()  //利用truss_decomposition计算所有边的trussness，对应边的trussness存储于trussness数组里   方法是每次处理sup最小的边   同时返回一个二维数组，a[i][j]表示trussness为i的第j个边的id;
        //同时初始化全局变量tussness的信息
    {
        cout << "trussness is caculating!" << endl;
        vector<vector<int>> Trussness_Table(maxsup + 3);

        vector<int> supbuffer;

        supbuffer = sup;

        vector<int>* bin = new vector<int>[maxsup + 1];   //bin为指向vector的指针，指针bin[i]指向的是支持度为i的边集合

        vector<std::unordered_set<int>> neig = neighbor_hash;

        for (int i = 0; i < m; ++i)
            bin[supbuffer[i]].push_back(i);

        vector<bool> del(m, false);
        for (int i = 0; i <= maxsup; ++i) {
            for (int j = 0; j < bin[i].size(); ++j) {
                int eid = bin[i][j];      //从支持度最小的边开始访问
                if (del[eid] == true) continue;
                else {
                    trussness[eid] = i + 2;
                    Trussness_Table[i + 2].push_back(eid);
                    if (trussness[eid] > maxTrussness) {
                        maxTrussness = trussness[eid];

                    }
                }


                del[eid] = true;   //删除该条边
                int x = edge2[eid].first;
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size()) {
                    int t = x;
                    x = y;
                    y = t;
                }
                //vector<int> comm;
                for (auto iter = neig[y].begin(); iter != neig[y].end(); ++iter)   //寻找与(x,y)构成三角形的边，将其支持度减1
                {
                    int w = *iter;
                    int e = edge[pair<int, int>(y, w)];
                    if (del[e] == true) continue;
                    if (neig[x].find(w) != neig[x].end())  //xyw构成三角形
                    {
                        
                        //comm.push_back(w);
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
                //common_neighbor[pair<int, int>(x, y)] = comm;
                //common_neighbor[pair<int, int>(y, x)] = comm;
                //neig[x].erase(y);
                //neig[y].erase(x);
            }

        }
        cout << "caculating finished!" << endl;
        delete[] bin;
        Truss_Table = Trussness_Table;
    }

 /*   void common()
    {
        
        for (int i = 0; i < m; i++)
        {
            int x = edge2[i].first;
            int y = edge2[i].second;
            for (auto iter= neighbor_hash[x].begin(); iter != neighbor_hash[x].end(); iter++)
            {
                int w = *iter;
                if (neighbor_hash[y].find(w) != neighbor_hash[y].end())
                {
                    if (common_neighbor[pair<int, int>(x, y)].find(w) == common_neighbor[pair<int, int>(x, y)].end())
                    {
                        common_neighbor[pair<int, int>(x, y)].insert(w);
                        common_neighbor[pair<int, int>(y, x)].insert(w);
                    }
                    
                }
            }
        }

    }*/


    void common() {

        common_neighbor.reserve(m * 2);   // 大幅减少 rehash

        for (int i = 0; i < m; i++) {
            int x = edge2[i].first;
            int y = edge2[i].second;

            // 取较小度的邻居集，提高效率
            const auto& A = neighbor_hash[x];
            const auto& B = neighbor_hash[y];
            const auto& small = (A.size() < B.size()) ? A : B;
            const auto& big = (A.size() < B.size()) ? B : A;

           auto& vec_xy = common_neighbor[{x, y}];
           auto& vec_yx = common_neighbor[{y, x}];

            vec_xy.clear();
            vec_yx.clear();

            for (int w : small) {
                if (big.find(w) != big.end()) {
                    vec_xy.push_back(w);
                    vec_yx.push_back(w);     // 保持对称
                }
            }
        }
    }

    vector<vector<int>> find_component(int k)  //根据trussness的值去寻找所有不连通的component子图（trussness=k-1）  传入存有trussness的二维表
    {
        cout << "component is finding" << endl;
        vector<vector<int>> allcomponent;  //存储所有component
        vector<int> onecomponent;    //存储一个component

        //cout<<Truss_Table[k-1].size()<<endl;
        if (Truss_Table[k - 1].size() > 0)   //防止truss为空
        {
            queue<int> buffer;//用于广度优先遍历的缓存队列
            vector<int> visited_edge;   //visit集合,标记某条边有没有被访问过,存储被访问过的边
            //这里需要初始化为-1，若不初始化为-1，则它会默认为0，编号为0的边会被识别为visited，漏掉访问，写成vector<int> visited_edge(truss[k - 1].size(),-1)
            //另一种改法是直接初始化，不要指定大小  写成vector<int> visited_edge
            vector<int> visited_vertex;    //记录已经广度遍历过的节点，避免重复搜索
            int Component_ID = 0;          //标记component的ID  调试用

            //for(int i=0;i<truss[k-1].size();i++)
            //{
            //cout<<edge2[truss[k-1][i]].first<<" ";
            // cout<<edge2[truss[k-1][i]].second<<" ";
            //cout<<endl;
            //}
            // cout<<endl;
            for (int i = 0; i < Truss_Table[k - 1].size(); i++)   //开始遍历一个trusscomponent
            {
                //cout<<edge2[truss[k-1][i]].first<<" ";
                //cout<<edge2[truss[k-1][i]].second<<" ";
                //cout<<endl;
                if (std::find(visited_edge.begin(), visited_edge.end(), Truss_Table[k - 1][i]) ==
                    visited_edge.end())  //某条边未被访问过   说明找到一个新的component
                    //find方法用于查找vector里的元素,若没找到，则返回一个指向vector末尾的迭代器  该查找方式时间复杂度为O(n)  可以优化到O(1)
                {
                    //cout<<"i="<<i<<"  ";
                    //cout<<truss[k-1][i]<<"未被访问"<<endl;


                    buffer.push(Truss_Table[k - 1][i]);    //利用队列进行广度优先遍历
                    //cout<<truss[k-1][i]<<"入队"<<endl;
                    while (buffer.empty() == false)    //寻找一个component
                    {
                        int eid = buffer.front();   //记下队头元素的标号
                        buffer.pop();//队头元素出队
                        //cout<<eid<<"出队"<<endl;
                        if (std::find(visited_edge.begin(), visited_edge.end(), eid) !=
                            visited_edge.end())    //若广度优先遍历过程中发现某条边已被访问，则什么都不做，跳过本次循环
                            continue;
                        else {
                            onecomponent.push_back(eid);  //否则就将边的编号存入component数组
                            visited_edge.push_back(eid);   //标记为已访问,将编号为eid的边加入visit集合
                            //cout<<eid<<"已访问"<<endl;
                        }

                        //开始广度优先遍历
                        int x = edge2[eid].first;  //存储边节点编号
                        int y = edge2[eid].second;
                        //寻找k-1-triangle相邻的部分

                        for (int j = 0; j < neighbor[x].size(); j++)  //寻找公共邻居
                        {
                            if (std::find(neighbor[y].begin(), neighbor[y].end(), neighbor[x][j]) != neighbor[y].end())  //找到一个公共节点
                            {
                                int eid2 = edge.find(pair<int, int>(x, neighbor[x][j]))->second;
                                int eid3 = edge.find(pair<int, int>(y, neighbor[x][j]))->second;
                                if (trussness[eid2] >= k - 1 && trussness[eid3] >= k - 1)
                                {
                                    if (trussness[eid2] == k - 1 && find(visited_edge.begin(), visited_edge.end(), eid2) == visited_edge.end())  //trussness=k-1且未被访问
                                    {
                                        buffer.push(eid2);
                                    }
                                    if (trussness[eid3] == k - 1 && find(visited_edge.begin(), visited_edge.end(), eid3) == visited_edge.end())  //trussness=k-1且未被访问
                                    {
                                        buffer.push(eid3);
                                    }
                                }

                            }
                        }



                    }
                    cout << Component_ID << endl;
                    Component_ID++;//component的ID+1,该变量存储componet的数量
                    allcomponent.push_back(onecomponent);//一轮广度遍历完成
                    onecomponent.clear();//清除onecomponent
                }
            }
            cout << "finish finding!" << endl;
            return allcomponent;
        }
        else
            //cout<<"error"<<endl;
            return allcomponent;  //返回一个空数组
    }



    vector<int> get_truss_with_anchor_node(vector<int> anchored_nodes, int k)   //anchor点 传入参数为anchor点集合  返回在k-truss中的边数量
    {
        vector<vector<int>> Trussness_Table(maxsup + 3);

        vector<int> supbuffer;

        vector<int> truss(m);

        supbuffer = sup;

        vector<int>* bin = new vector<int>[maxsup + 1];   //bin为指向vector的指针，指针bin[i]指向的是支持度为i的边集合

        vector<std::unordered_set<int>> neig = neighbor_hash;

        vector<int> anchored_edges; //只要支持度大于0，就不被删除  anchor点相连的边为anchor edge

        //初始化anchor边

        for (int i = 0; i < anchored_nodes.size(); i++)
        {
            for (int j = 0; j < neighbor[anchored_nodes[i]].size(); j++)
            {
                //pair<int, int> p = make_pair(i, neighbor[i][j]);
                int eid = edge.find(make_pair(anchored_nodes[i], neighbor[anchored_nodes[i]][j]))->second;
                anchored_edges.push_back(eid);
            }
        }


        for (int i = 0; i < m; ++i)
        {
            if (find(anchored_edges.begin(), anchored_edges.end(), i) == anchored_edges.end())  //anchor边不删除
                bin[supbuffer[i]].push_back(i);
        }


        vector<bool> del(m, false);
        for (int i = 0; i < k - 2; ++i) {
            for (int j = 0; j < bin[i].size(); ++j) {
                int eid = bin[i][j];      //从支持度最小的边开始访问
                if (del[eid] == true) continue;
                else {
                    truss[eid] = i + 2;
                    //Trussness_Table[i + 2].push_back(eid);

                }


                del[eid] = true;   //删除该条边
                int x = edge2[eid].first;
                int y = edge2[eid].second;
                if (neighbor[x].size() < neighbor[y].size()) {
                    int t = x;
                    x = y;
                    y = t;
                }
                for (auto iter = neig[y].begin(); iter != neig[y].end(); ++iter)   //寻找与(x,y)构成三角形的边，将其支持度减1
                {
                    int w = *iter;
                    int e = edge[pair<int, int>(y, w)];
                    if (del[e] == true) continue;
                    if (neig[x].find(w) != neig[x].end())  //xyw构成三角形
                    {
                        e = edge[pair<int, int>(x, w)];
                        if (del[e] == true) continue;
                        //if (supbuffer[e] > i) 
                        {
                            supbuffer[e]--;
                            if (find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())
                                bin[supbuffer[e]].push_back(e);
                        }
                        e = edge[pair<int, int>(y, w)];
                        //if (supbuffer[e] > i) 
                        {
                            supbuffer[e]--;
                            if (find(anchored_edges.begin(), anchored_edges.end(), e) == anchored_edges.end())
                                bin[supbuffer[e]].push_back(e);
                        }
                    }
                }
                neig[x].erase(y);
                neig[y].erase(x);
            }


        }


        int n = 0;
        for (int i = 0; i < anchored_edges.size(); i++)
        {
            if (supbuffer[anchored_edges[i]] == 0)
            {
                n++;
                del[anchored_edges[i]] = true;
            }
        }


        vector<int> truss_edges;

        for (int i = 0; i < del.size(); i++)  //删除支持度为0的anchor边
        {
            if (del[i] == false)
            {
                //cout << i << endl;
                //n++;
                truss_edges.push_back(i);
            }
        }
        //cout << n << endl;
        //cout << "caculating finished!" << endl;
        delete[] bin;
        //Truss_Table = Trussness_Table;
        return truss_edges;
    }

    //以下为输出调试函数





    

    void find_Component_information()
    {
        ofstream file("result");
        for (int i = 4; i <= maxTrussness; i++)
        {
            vector<vector<int>> buffer;
            buffer = find_component(i);
            if (buffer.size() > 0)
            {
                int maxnumber = 0;
                int smallestnumber = INT_MAX;
                float average = 0;
                file << i - 1 << "—component信息如下" << endl;
                file << "component数量为" << buffer.size() << endl;
                for (int j = 0; j < buffer.size(); j++)
                {
                    average = average + buffer[j].size();
                    if (maxnumber < buffer[j].size())
                        maxnumber = buffer[j].size();
                    if (smallestnumber > buffer[j].size())
                        smallestnumber = buffer[j].size();
                }
                file << "边数量最多的component有" << maxnumber << "条" << endl;
                file << "边数量最少的component有" << smallestnumber << "条" << endl;
                file << "平均每个component有" << average / buffer.size() << "条" << endl;
                file << endl;
                file << endl;
            }

        }

    }

    void output_component(int k)//打印出所有k-1的component信息
    {
        vector<vector<int>> buffer;
        buffer = find_component(k);
        for (int i = 0; i < buffer.size(); i++)
        {
            cout << "i=" << i << ":  " << endl;
            for (int j = 0; j < buffer[i].size(); j++)
            {
                cout << edge2[buffer[i][j]].first << "   " << edge2[buffer[i][j]].second << endl;
            }
            cout << endl;
        }
    }

    void output_trussness()
    {
        for (int i = 0; i < trussness.size(); i++)
        {
            cout << "第" << i << "条边的trussness    ";
            cout << edge2[i].first << " ";
            cout << edge2[i].second << ": ";
            cout << trussness[i] << endl;
        }
    }

    void output_trusstable()
    {
        for (int i = 0; i < Truss_Table.size(); i++)
        {
            if (Truss_Table[i].size() != 0)
            {
                cout << "trussness=" << i << "的边数量为"<< Truss_Table[i].size() << endl;
                //for (int j = 0; j < Truss_Table[i].size(); j++)
                //{

                   // cout << edge2[Truss_Table[i][j]].first << "  " << edge2[Truss_Table[i][j]].second << "| ";
                //}
                cout << endl;
            }

        }
    }

    void outputneighbor()   //输出每个节点邻居，调试用
    {
        for (int i = 1; i <= n; i++)
        {
            cout << "第" << i << "个节点的邻居： ";
            for (int j = 0; j < neighbor[i].size(); j++)
            {
                cout << neighbor[i][j] << " ";
            }
            cout << endl;
        }
    }

    void outputsupport()  //输出所有边的sup
    {
        for (int i = 0; i < sup.size(); i++)
        {
            cout << "第" << i << "条边的sup    ";
            cout << edge2[i].first << " ";
            cout << edge2[i].second << ": ";
            cout << sup[i] << endl;
        }
    }

};


//class component
//{
//public:
//    vector<vector<int>> neighbor;//指向vector的指针g 被指向的存储对应节点的邻居标号。存储的是节点编号     //节点标号从0开始，边标号从0开始
//    unordered_map<pair<int, int>, int, PairHash, PairEqual> edge;//存储边的信息,pair<int int>为一条边的两个端点的标号，map中的另一个参数为边的标号,表示第几条边
//    vector<pair<int, int>> edge2;//存储边  可以通过edge2[eid]的方式访问，每条边存储一次
//    vector<pair<int, int>> edge3;//存储trussness=k的边
//    vector<bool> ledgeset;  //标记在该component中trussness小的边 true为存在
//    vector<bool> hedgeset;  //标记在该component中trussness大的边 true为存在
//    int k;
//
//
//
//    void Init(int m, int n)
//    {
//        neighbor.resize(n + 1);  //+1防止数组越界
//        edge2.resize(m + 1);
//        ledgeset.resize(m + 1, false);
//        hedgeset.resize(m + 1, false);
//    }
//};




using u32 = uint32_t;

/**
 * @brief 三角形键（三个端点，顺序无关）
 */
struct TriKey {
    u32 a, b, c;
    TriKey() = default;

    TriKey(u32 x, u32 y, u32 z) {
        // 排序保证顺序无关
        u32 arr[3] = { x, y, z };
        sort(arr, arr + 3);
        a = arr[0]; b = arr[1]; c = arr[2];
    }

    bool operator==(const TriKey& o) const {
        return a == o.a && b == o.b && c == o.c;
    }
};

// -------------------------------------------
// 安全哈希函数
// -------------------------------------------
struct TriHash {
    size_t operator()(const TriKey& k) const noexcept {
        size_t h1 = std::hash<u32>()(k.a);
        size_t h2 = std::hash<u32>()(k.b);
        size_t h3 = std::hash<u32>()(k.c);
        // 简单组合，安全且无指针访问
        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};



class TriangleSet {
public:
    /// 构造函数，可传入预计三角形数量以预分配空间
    explicit TriangleSet(size_t expected_tris = 0) {
        tris.reserve(expected_tris * 3);
        tri_index.reserve(expected_tris * 2);
    }

    /// 插入一个三角形
    void insert(u32 u, u32 v, u32 w) {
        uint32_t tid = static_cast<uint32_t>(tris.size() / 3);
        tris.push_back(u);
        tris.push_back(v);
        tris.push_back(w);
        tri_index.emplace(TriKey(u, v, w), tid);
    }

    /// 批量构建索引（如果先填充 tris 后再建索引）
    void build_index() {
        tri_index.clear();
        size_t tri_count = tris.size() / 3;
        tri_index.reserve(tri_count * 2);
        for (uint32_t i = 0; i < tri_count; ++i) {
            u32 u = tris[3 * i];
            u32 v = tris[3 * i + 1];
            u32 w = tris[3 * i + 2];
            tri_index.emplace(TriKey(u, v, w), i);
        }
    }

    /// 判断某个三角形是否存在（O(1) 平均复杂度）
    bool exists(u32 u, u32 v, u32 w) const {
        return tri_index.find(TriKey(u, v, w)) != tri_index.end();
    }

    /// 获取三角形 id（若不存在返回 UINT32_MAX）
    uint32_t get_id(u32 u, u32 v, u32 w) const {
        auto it = tri_index.find(TriKey(u, v, w));
        return (it == tri_index.end()) ? UINT32_MAX : it->second;
    }

    /// 返回总三角形数量
    size_t size() const { return tris.size() / 3; }

    /// 清空所有数据
    void clear() {
        tris.clear();
        tri_index.clear();
    }

private:
    vector<u32> tris; ///< 紧凑存储所有三角形端点 [u0,v0,w0, u1,v1,w1, ...]
    unordered_map<TriKey, uint32_t, TriHash> tri_index; ///< 三角形哈希索引
};


class Marks {
public:
    // 线程独有的静态变量
    thread_local static std::vector<long int> ifexist;
    thread_local static int* s;
    thread_local static std::vector<long int> discard;
    thread_local static std::vector<long int> visited;
    thread_local static std::vector<long int> used_to_suv;
    thread_local static std::vector<long int> proccessed;
    thread_local static std::vector<long int> suv;
    


    thread_local static long int ifexist_mark;
    //thread_local static int s_mark;
    thread_local static long int discard_mark;
    thread_local static long int visited_mark;
    thread_local static long int used_to_suv_mark;
    thread_local static long int proccessed_mark;
    thread_local static long int suv_mark;
    // 初始化（在每个线程内调用一次即可）
    static void init(int size) {
        ifexist.resize(size);
        //s.resize(size);
        discard.resize(size);
        visited.resize(size);
        used_to_suv.resize(size);
        proccessed.resize(size);
        suv.resize(size);
        if(s==nullptr)  s=new int[size]();
        ifexist_mark = 1;
        //s_mark = 1;
        discard_mark = 1;
        visited_mark = 1;
        used_to_suv_mark = 1;
        proccessed_mark = 1;
        suv_mark = 1;
        memset(ifexist.data(), 0, ifexist.size() * sizeof(long int));
        memset(suv.data(), 0, suv.size() * sizeof(long int));
        memset(discard.data(), 0, discard.size() * sizeof(long int));
        memset(visited.data(), 0, visited.size() * sizeof(long int));
        memset(proccessed.data(), 0, proccessed.size() * sizeof(long int));
        memset(used_to_suv.data(), 0, used_to_suv.size() * sizeof(long int));
    }

    // 当 mark 值过大时，重置为 0 并清空数组
    static void reset(int max_mark) {
        if (ifexist_mark > max_mark) {
            memset(ifexist.data(), 0, ifexist.size() * sizeof(long int));
            ifexist_mark = 1;
        }
        if (suv_mark > max_mark) {
            memset(suv.data(), 0, suv.size() * sizeof(long int));
            suv_mark = 1;
        }
        if (discard_mark > max_mark) {
            memset(discard.data(), 0, discard.size() * sizeof(long int));
            discard_mark = 1;
        }
        if (visited_mark > max_mark) {
            memset(visited.data(), 0, visited.size() * sizeof(long int));
            visited_mark = 1;
        }
        if (used_to_suv_mark > max_mark) {
            memset(used_to_suv.data(), 0, used_to_suv.size() * sizeof(long int));
            used_to_suv_mark = 1;
        }
        if (proccessed_mark > max_mark) {
            memset(proccessed.data(), 0, proccessed.size() * sizeof(long int));
            proccessed_mark = 1;
        }

        
    }

    static void print_marks() {
        std::cout << "ifexist_mark      = " << ifexist_mark << "\n"
            << "discard_mark     = " << discard_mark << "\n"
            << "visited_mark     = " << visited_mark << "\n"
            << "used_to_suv_mark = " << used_to_suv_mark << "\n"
            << "proccessed_mark  = " << proccessed_mark << "\n"
            << "suv_mark         = " << suv_mark << "\n";
    }

    ~Marks()
    {
        delete[] s;
    }
};


// 静态线程局部变量定义
//thread_local std::vector<int> Marks::ifexist;
////thread_local std::vector<int> Marks::s;
//thread_local std::vector<int> Marks::discard;
//thread_local std::vector<int> Marks::visited;
//thread_local std::vector<int> Marks::used_to_suv;
//thread_local std::vector<int> Marks::proccessed;
//
//thread_local int Marks::ifexist_mark = 1;
////thread_local int Marks::s_mark = 1;
//thread_local int Marks::discard_mark = 1;
//thread_local int Marks::visited_mark = 1;
//thread_local int Marks::used_to_suv_mark = 1;
//thread_local int Marks::proccessed_mark = 1;

#endif //TEST_GRAPH_H
