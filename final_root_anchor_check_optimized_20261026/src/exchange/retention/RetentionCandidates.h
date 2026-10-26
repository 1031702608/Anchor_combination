#pragma once

// 保留集候选的数据层：后缀定位器、旧收益依赖标签、I/D/K/J 恢复及稀疏键驻留。
// 定位器保存 root、后缀长度和价值校验量；真正提交删除后端前恢复完整证书。
#include "exchange/candidates/CurrentSupportModel.h"

namespace atr { namespace certificate_portfolio { namespace current_absolute_profile {
namespace ca=current_support_adapter;
namespace rv=current_root_view;

struct Entry {
    long long value=-1;
    int root_edge=-1;
    std::size_t active_count=0;
    bool helper_replacement=false;
};

// root 标识和收益校验用于确认缓存定位仍对应当前模型的同一后缀。
inline CertificateAction restore(const Graph& graph,const std::vector<int>& anchors,
        const std::vector<int>& current,const ca::Model& model,const Entry& entry) {
    ca::require(entry.value>0,"empty profile locator");
    const auto view=rv::make(model);
    const auto adjacency=rooted_detail::core_adjacency(view);
    const auto roots=rooted_detail::initial_frontier_components(view,adjacency);
    std::vector<int> selected;
    for(const auto& root:roots)if(model.edges.at(root.front())==entry.root_edge) {
        selected=root;break;
    }
    ca::require(!selected.empty(),"profile root not found");
    const auto distance=rooted_detail::distances_from_roots(adjacency,selected);
    const auto order=rooted_detail::peeling_order(view,distance);
    CertificateAction action;bool found=false;
    const auto base=ca::original_support(model);
    std::unique_ptr<anchor_replacement::Index> replacement;
    if(entry.helper_replacement)replacement=std::make_unique<anchor_replacement::Index>(ca::replacement_index(model));
    std::vector<std::size_t> rank(model.edges.size());
    for(std::size_t j=0;j<order.size();++j)rank[order[j]]=j;
    ca::Prepared(graph,anchors,current,base).scan(order,[&](const auto& observation) {
        if(observation.active_count!=entry.active_count)return;
        action=observation.action();found=true;
        if(!entry.helper_replacement)return;
        const auto choice=replacement->choose(observation.incoming,observation.required(),
            [&](int p){return observation.support[p];},
            [&](int p){return rank[p]>=order.size()-observation.active_count;});
        ca::require(choice.improved(),"restored replacement must strictly save anchors");
        std::set<int> boundary(action.boundary_anchors.begin(),action.boundary_anchors.end());
        for(int e:choice.promoted)boundary.erase(e);
        boundary.insert(choice.helpers.begin(),choice.helpers.end());
        boundary.insert(choice.required.begin(),choice.required.end());
        action.boundary_anchors.assign(boundary.begin(),boundary.end());
        action.followers.insert(action.followers.end(),choice.promoted.begin(),choice.promoted.end());
        std::sort(action.followers.begin(),action.followers.end());
    });
    ca::require(found,"profile suffix not found");
#if ATR_DIAGNOSTICS
    long long value=0;
    for(int e:action.followers)value+=static_cast<long long>(model.source)+1-graph.trussness.at(e);
    ca::require(value==entry.value,"restored certificate value mismatch");
#endif
    return action;
}
}}}

// 构建旧提升单元的保留标签，并恢复新增 I、必保留 D、实际保留 K 和下一状态 J。

#include "exchange/retention/RetentionLabelCompletion.h"

namespace atr { namespace certificate_portfolio { namespace current_raw_retention {
namespace ca=current_support_adapter;
namespace cn=current_support_native;
namespace ap=current_absolute_profile;
namespace rl=atr::retention_labels;
using Mask=rl::Mask;

// 非空标签按整数位集编号；weights 最后一槽是无锚边依赖的常数。
struct Labels {
    std::vector<Mask> masks; 
    std::vector<long long> weights; 
    std::vector<std::vector<std::pair<int,long long>>> by_edge;
    std::vector<int> cover;
    cn::IndexResult index;
    long long units=0;
};

// 按最大交叉度选择覆盖点；同度取最小标签编号，保持枚举次序。
inline std::vector<int> crossing_cover(const std::vector<Mask>& labels) {
    std::vector<std::pair<int,int>> pairs;
    for(std::size_t i=0;i<labels.size();++i)for(std::size_t j=i+1;j<labels.size();++j)
        if(rl::crosses(labels[i],labels[j]))pairs.emplace_back(i,j);
    std::vector<int> cover;
    while(!pairs.empty()) {
        std::vector<std::size_t> degree(labels.size(),0);
        for(auto p:pairs){++degree[p.first];++degree[p.second];}
        int chosen=0;
        for(std::size_t j=1;j<degree.size();++j)if(degree[j]>degree[chosen])chosen=j;
        ca::require(degree[chosen]>0,"cover without crossing");cover.push_back(chosen);
        pairs.erase(std::remove_if(pairs.begin(),pairs.end(),[&](auto p){
            return p.first==chosen||p.second==chosen;}),pairs.end());
    }
    return cover;
}

// 查询全部旧提升单元的锚边依赖，三角形事件域与当前模型构建一致。
inline Labels build_labels(const Graph& g,const std::vector<int>& A,
                           const std::vector<int>& h,const std::vector<cn::Triangle>& triangles) {
    ca::require(h.size()==std::size_t(g.m)&&g.trussness.size()==h.size(),"label dimensions");
    ca::require(ca::ordered_unique(A),"label anchor order");
    std::vector<bool> pinned(g.m,false);for(int a:A)pinned.at(a)=true;
    std::vector<cn::Event> events;
    // 与模型构建一致，临时普通边列表在各三角形间复用。
    std::vector<int> ordinary;ordinary.reserve(3);
    for(const auto&t:triangles) {
        ordinary.clear();int k=std::numeric_limits<int>::max();
        for(int e:t)if(!pinned.at(e)){ordinary.push_back(e);k=std::min(k,h[e]);}
        if(ordinary.empty())continue;
        for(std::size_t i=0;i<ordinary.size();++i)for(std::size_t j=i+1;j<ordinary.size();++j) {
            int e=ordinary[i],f=ordinary[j],lo=std::max(g.trussness[e],g.trussness[f])+1;
            if(lo<=k)events.push_back({0,e,f,lo,k});
        }
        for(int e:ordinary)for(int a:t)if(pinned[a]) {
            int lo=std::max(g.trussness[e],g.trussness[a])+1;
            if(lo<=k)events.push_back({1,e,a,lo,k});
        }
    }
    std::vector<cn::Query> queries;
    for(int e=0;e<g.m;++e)if(!pinned[e]) {
        ca::require(h[e]>=g.trussness[e]&&h[e]<std::numeric_limits<int>::max(),"label height range");
        for(int k=g.trussness[e]+1;k<=h[e];++k)queries.emplace_back(e,k);
    }
    Labels out;out.index=cn::index(g.m,A,events,std::move(queries));
    std::map<Mask,int,rl::NumericLess> ids;
    for(const auto& item:out.index.labels)if(rl::count(item.second.mask))ids.emplace(item.second.mask,0);
    for(auto& item:ids){item.second=out.masks.size();out.masks.push_back(item.first);}
    out.weights.assign(out.masks.size()+1,0);out.by_edge.resize(g.m);

    // index.labels 按 (edge,target) 排序，一条边完成后写入其有序标签计数。
    std::map<int,long long> edge_counts;int current_edge=-1;
    for(const auto& item:out.index.labels) {
        const int edge=item.first.first;
        if(edge!=current_edge) {
            if(current_edge>=0)out.by_edge[current_edge].assign(edge_counts.begin(),edge_counts.end());
            edge_counts.clear();current_edge=edge;
        }
        const int j=rl::count(item.second.mask)?ids.at(item.second.mask):out.masks.size();
        ++out.weights[j];++edge_counts[j];++out.units;
    }
    if(current_edge>=0)out.by_edge[current_edge].assign(edge_counts.begin(),edge_counts.end());
    out.cover=crossing_cover(out.masks);return out;
}

// q=|I|；required 是必保留 D；weights 是候选扣减后的旧标签权重 w。
struct Key {
    int q=0;Mask required;std::vector<long long> weights;
    bool operator<(const Key& o) const {
        return std::tie(q,required,weights)<std::tie(o.q,o.required,o.weights);
    }
};
// B=sum_F(target-baseline)=follower_uplift+active_credit-addition_credit；upper=B+sum(w)。
struct Item {
    Key key;
    long long B=0,upper=0;
    std::size_t model=0,serial=0;
    ap::Entry locator;
};
struct Statistics {
    std::size_t models=0,orders=0,suffixes=0,raw=0,representatives=0;
};

// 观察回调只报告进度，不返回候选选择或停止决定。
inline void (*construction_progress)(std::size_t,std::size_t,const Statistics&)=nullptr;
struct Selection {
    bool exchange=false;
    long long H=0;
    Item item;
    Mask kept;
};
struct Reconstruction {
    std::vector<int> I,D,K,J;
    CertificateAction action;
};
// 按选定 root/后缀位置恢复 I/D/K/J，并核验预算、唯一性与必保留集合。
inline Reconstruction restore(const Graph& g,const std::vector<int>& A,const std::vector<int>& h,
        const std::vector<ca::Model>& models,const Selection& selected) {
    Reconstruction out;
    if(!selected.exchange){out.K=A;out.J=A;return out;}
    out.action=ap::restore(g,A,h,models.at(selected.item.model),selected.item.locator);
    for(int e:out.action.boundary_anchors)
        (std::binary_search(A.begin(),A.end(),e)?out.D:out.I).push_back(e);
    out.K=cn::decode(selected.kept,A);out.J=out.K;
    out.J.insert(out.J.end(),out.I.begin(),out.I.end());std::sort(out.J.begin(),out.J.end());
    ca::require(out.J.size()==A.size()&&ca::ordered_unique(out.J),"restored budget/identity");
    ca::require(out.I.size()==std::size_t(selected.item.key.q)&&
                out.D==cn::decode(selected.item.key.required,A),"restored q/D");
    return out;
}
}}}

// 稀疏扣减是原有分组键的等价表示；每个唯一键只展开一次完整权重，候选仍逐个保留。

#include <memory>
#include <unordered_map>
namespace atr { namespace certificate_portfolio { namespace sparse_keys {
namespace rr=current_raw_retention;
using Debit=std::vector<std::pair<int,long long>>;
struct Key {
    int q;rr::Mask required;Debit excluded;
    bool operator==(const Key& o)const{
        return std::tie(q,required,excluded)==std::tie(o.q,o.required,o.excluded);
    }
};
// 索引不参与遍历排序；哈希覆盖完整键，冲突仍由精确相等判断区分。
struct KeyHash {
    std::size_t operator()(const Key& key)const{
        std::size_t hash=0;
        const auto mix=[&](std::size_t value){hash^=value+0x9e3779b97f4a7c15ULL+(hash<<6)+(hash>>2);};
        mix(std::hash<int>{}(key.q));mix(key.required.size());
        for(auto word:key.required)mix(std::hash<decltype(word)>{}(word));
        mix(key.excluded.size());
        for(auto debit:key.excluded){mix(std::hash<int>{}(debit.first));mix(std::hash<long long>{}(debit.second));}
        return hash;
    }
};
struct Context {const rr::Labels* labels;};
class Interner;
// 完整键和权重和不可变；共享上下文验证标签来自同一轮。
class Record {
    friend class Interner;
    Record(rr::Key k,long long s,std::shared_ptr<const Context> c)
        :key_(std::move(k)),sum_(s),context_(std::move(c)){}
    const rr::Key key_;
    const long long sum_;
    const std::shared_ptr<const Context> context_;
public:
    const rr::Key& key()const{return key_;}
    long long sum()const{return sum_;}
    const std::shared_ptr<const Context>& context()const{return context_;}
};
struct Work {
    std::size_t lookups=0,debit_entries=0,groups=0,dense_weight_slots=0;
};
class Interner {
    const rr::Labels& labels_;
    std::shared_ptr<const Context> context_;
    std::unordered_map<Key,std::shared_ptr<const Record>,KeyHash> ids_;
    Work work_;
public:
    explicit Interner(const rr::Labels& l):labels_(l),context_(std::make_shared<Context>(Context{&l})){
        rr::ca::require(l.weights.size()==l.masks.size()+1,"sparse key dimensions");
        rr::ca::require(std::all_of(l.weights.begin(),l.weights.end(),[](long long x){return x>=0;}),"negative label weight");
        rr::ca::require(std::accumulate(l.weights.begin(),l.weights.end(),0LL)==l.units,"sparse key total");
    }
    // 扣减项按标签编号严格递增；首次见该键才展开完整权重。
    std::shared_ptr<const Record> get(int q,const rr::Mask& required,const Debit& excluded){
        if constexpr (atr::diagnostics_enabled) { ++work_.lookups;work_.debit_entries+=excluded.size(); }
        int previous=-1;long long debit=0;
        for(auto d:excluded){
            rr::ca::require(d.first>previous&&d.first>=0&&std::size_t(d.first)<labels_.weights.size(),"noncanonical debit indices");
            rr::ca::require(d.second>0&&d.second<=labels_.weights[d.first],"invalid debit count");
            previous=d.first;debit+=d.second;
        }
        auto [found,inserted]=ids_.try_emplace(Key{q,required,excluded});
        if(!inserted)return found->second;
        auto weights=labels_.weights;for(auto d:excluded)weights[d.first]-=d.second;
        auto record=std::shared_ptr<const Record>(new Record(rr::Key{q,required,std::move(weights)},labels_.units-debit,context_));
        found->second=record;if constexpr (atr::diagnostics_enabled) { ++work_.groups;work_.dense_weight_slots+=labels_.weights.size(); }
        return record;
    }
    const Work& work()const{return work_;}
};
struct Item {
    std::shared_ptr<const Record> key;
    long long B=0,upper=0;
    std::size_t model=0,serial=0;
    current_absolute_profile::Entry locator;
};
// 保留稀疏/普通两种配置，each 原序移动候选，不重排或去重。
struct Batch {
    bool compact=false;
    std::vector<rr::Item> dense;
    std::vector<Item> sparse;
    Work key_work;
    std::size_t size()const{return compact?sparse.size():dense.size();}
    template<class Emit>void each(Emit emit){
        if(compact){for(auto& x:sparse)emit(std::move(x));}
        else {for(auto& x:dense)emit(std::move(x));}
    }

};
}}}
