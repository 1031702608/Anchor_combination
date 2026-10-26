#pragma once

// 交换路径枚举：多 root 顺序 → 预算前缀 → 稀疏检查点 → 同一优先级下的删除尾部。
// 前缀跳过只覆盖不可能满足预算的状态，保留原 BFS 距离、候选域和枚举顺序。

// 流式枚举复用共用 root 规则；完整路径末个初始缺额变量区分不同 root 组。
#include "exchange/candidates/CurrentSupportModel.h"

namespace atr { namespace certificate_portfolio { namespace current_raw_retention {
inline bool stream_frontier_orders=false;

template<class EmitOrder>
void enumerate_frontier_component_orders(
        const canonical_detail::CertificateModel& model,EmitOrder emit_order) {
    if(!stream_frontier_orders) {
        ::atr::certificate_portfolio::enumerate_frontier_component_orders(model,emit_order);
        return;
    }
    const auto adjacency=rooted_detail::core_adjacency(model);
    const auto roots_all=rooted_detail::initial_frontier_components(model,adjacency);
    for(const auto& roots:roots_all) {
        const auto distance=rooted_detail::distances_from_roots(adjacency,roots);
        const auto order=rooted_detail::peeling_order(model,distance);
        if(order.size()!=model.core_edges.size())continue;
        // 各 root 组互不相交，因此此模式无须保存所有完整序列来去重。
        std::vector<int> root_edges;root_edges.reserve(roots.size());
        for(int p:roots)root_edges.push_back(model.core_edges.at(p));
        std::sort(root_edges.begin(),root_edges.end());
        emit_order(root_edges,order);
    }
}
}}}

// 前缀/稀疏检查点共享同一局部视图，避免为每个 root 重建模型。
#include <vector>
namespace atr { namespace certificate_portfolio { namespace lower_helper_frontier {
struct View {
    std::vector<int> edges, support;
    std::vector<unsigned char> permanent;
    std::vector<std::vector<int>> roles, incident, adjacency, roots;
};
}}}

// 由永久缺额变量数定位预算检查点；被跳过的前缀不能满足换入预算。
namespace atr { namespace certificate_portfolio { namespace helper_prefix_batch {
namespace hf=lower_helper_frontier;
namespace cn=current_support_native;
struct Checkpoint {
    std::vector<int> distance,support;
    std::vector<unsigned char> alive,broken;
    std::size_t removed=0;
    int delta=-1;
};
inline Checkpoint cut(int source,const hf::View&v,const std::vector<int>&root,std::size_t budget) {
    Checkpoint out;const int n=v.edges.size();
    out.distance=rooted_detail::distances_from_roots(v.adjacency,root);
    out.support=v.support;out.alive.assign(n,1);out.broken.assign(v.roles.size(),0);
    std::size_t nz=0;std::vector<std::size_t>hist(n+1,0);
    for(int p=0;p<n;++p)if(v.permanent[p]){++nz;++hist[std::min(n,out.distance[p])];}
    if(nz>budget) {
        std::size_t count=0;int bucket=0;
        for(;bucket<=n;++bucket){count+=hist[bucket];if(count>budget)break;}
        cn::require(bucket<=n,"missing critical budget shell");
        out.delta=bucket==n?std::numeric_limits<int>::max()/4:bucket;
        auto eligible=[&](int p){return out.alive[p]&&out.distance[p]>out.delta
            &&out.support[p]<source-1;};
        std::vector<int>queue;
        for(int p=0;p<n;++p)if(eligible(p))queue.push_back(p);
        for(std::size_t j=0;j<queue.size();++j) {
            int p=queue[j];if(!eligible(p))continue;
            out.alive[p]=0;++out.removed;
            for(int t:v.incident[p]){if(out.broken[t])continue;
                out.broken[t]=1;
                for(int q:v.roles[t])if(out.alive[q]){--out.support[q];if(eligible(q))queue.push_back(q);}
            }
        }
        std::size_t protected_z=0;
        for(int p=0;p<n;++p)if(v.permanent[p]&&out.distance[p]<=out.delta){
            cn::require(out.alive[p],"protected permanent vertex removed");++protected_z;}
        cn::require(protected_z>budget,"batch lower bound lost");
    }
    return out;
}
inline std::vector<int> tail(int source,const hf::View&v,Checkpoint state) {
    using Entry=std::tuple<int,int,int,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>>queue;
    auto eligible=[&](int p){return state.alive[p]&&state.support[p]<source-1;};
    auto schedule=[&](int p){if(eligible(p))queue.emplace(-state.distance[p],state.support[p],v.edges[p],p);};
    for(std::size_t p=0;p<v.edges.size();++p)schedule(p);
    std::vector<int>out;
    while(!queue.empty()) {
        auto x=queue.top();queue.pop();int p=std::get<3>(x);
        if(!eligible(p)||state.support[p]!=std::get<1>(x))continue;
        state.alive[p]=0;out.push_back(p);
        for(int t:v.incident[p])if(!state.broken[t]) {
            state.broken[t]=1;
            for(int q:v.roles[t])if(state.alive[q]){--state.support[q];schedule(q);}
        }
    }
    cn::require(out.size()+state.removed==v.edges.size(),"batch tail stuck");return out;
}
}}}

// 依据首条合法删除序列建立传播索引，求检查点必须保留的精确变量域。
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace peel_envelope {
inline void require(bool p,const char* message) {
    if(!p)throw std::runtime_error(message);
}
struct Result {
    std::vector<int> potential,retained;
    std::uint64_t arc_tail_visits=0,role_incidence_visits=0,peel_incidence_visits=0;
};
class Index {
    struct Arc {int head,tails;};
    int n_,theta_;
    std::vector<std::vector<int>> roles_,incident_,outgoing_;
    std::vector<int> base_;
    std::vector<Arc> arcs_;
    std::uint64_t epoch_=0;
    std::vector<std::uint64_t> active_,pinned_,count_epoch_,arc_epoch_,role_epoch_;
    std::vector<int> counts_,remaining_,support_;
    std::vector<unsigned char> alive_,role_alive_;
public:
    Index(int n,const std::vector<std::vector<int>>& roles,
          const std::vector<int>& order,int theta):n_(n),theta_(theta),roles_(roles),
          incident_(n),outgoing_(n),base_(n,0),active_(n),pinned_(n),
          count_epoch_(n),role_epoch_(roles.size()),counts_(n),support_(n),
          alive_(n),role_alive_(roles.size()) {
        // 排列位置仅用于构造时的合法性检查与角色排序。
        std::vector<int> rank(n,-1);
        require(n>=0&&theta>0&&order.size()==std::size_t(n),"incomplete envelope order");
        for(int i=0;i<n;++i){int p=order[i];require(p>=0&&p<n&&rank[p]<0,"invalid permutation");rank[p]=i;}
        for(std::size_t t=0;t<roles_.size();++t) {
            auto v=roles_[t];require(!v.empty()&&v.size()<=3,"role arity");
            for(int p:v){require(p>=0&&p<n,"role vertex");incident_[p].push_back(t);}
            std::sort(v.begin(),v.end(),[&](int a,int b){return rank[a]<rank[b];});
            require(std::adjacent_find(v.begin(),v.end())==v.end(),"duplicate vertex within role");
            ++base_[v.front()];
            for(std::size_t j=1;j<v.size();++j){int a=arcs_.size();arcs_.push_back({v[j],int(j)});
                for(std::size_t i=0;i<j;++i)outgoing_[v[i]].push_back(a);}
        }
        for(int s:base_)require(s<theta_,"order not a complete threshold peel");
        arc_epoch_.assign(arcs_.size(),0);remaining_.resize(arcs_.size());
    }
    int support(int p)const {
        require(p>=0&&p<n_&&active_[p]==epoch_&&alive_[p],"support of nonretained vertex");
        return support_[p];
    }
    Result query(const std::vector<int>& pins) {
        require(epoch_!=std::numeric_limits<std::uint64_t>::max(),"envelope epoch overflow");++epoch_;
        Result r;
        auto activate=[&](int p){if(active_[p]!=epoch_){active_[p]=epoch_;r.potential.push_back(p);}};
        for(int p:pins){require(p>=0&&p<n_,"invalid pin");pinned_[p]=epoch_;activate(p);}
        for(std::size_t j=0;j<r.potential.size();++j) {
            int p=r.potential[j];
            for(int a:outgoing_[p]) {
                if constexpr (atr::diagnostics_enabled) ++r.arc_tail_visits;
                if(arc_epoch_[a]!=epoch_){arc_epoch_[a]=epoch_;remaining_[a]=arcs_[a].tails;}
                require(remaining_[a]>0,"arc tail counted twice");
                if(--remaining_[a])continue;
                int q=arcs_[a].head;
                if(count_epoch_[q]!=epoch_){count_epoch_[q]=epoch_;counts_[q]=0;}
                if(base_[q]+(++counts_[q])>=theta_)activate(q);
            }
        }
        for(int p:r.potential){alive_[p]=1;support_[p]=0;}
        for(int p:r.potential)for(int t:incident_[p]) {
            if constexpr (atr::diagnostics_enabled) ++r.role_incidence_visits;
            if(role_epoch_[t]==epoch_)continue;
            role_epoch_[t]=epoch_;role_alive_[t]=1;
            for(int q:roles_[t])if(active_[q]!=epoch_)role_alive_[t]=0;
            if(role_alive_[t])for(int q:roles_[t])++support_[q];
        }
        auto eligible=[&](int p){return alive_[p]&&pinned_[p]!=epoch_&&support_[p]<theta_;};
        std::vector<int> queue;
        for(int p:r.potential)if(eligible(p))queue.push_back(p);
        for(std::size_t j=0;j<queue.size();++j){int p=queue[j];if(!eligible(p))continue;
            alive_[p]=0;
            for(int t:incident_[p]) {
                if constexpr (atr::diagnostics_enabled) ++r.peel_incidence_visits;
                if(role_epoch_[t]!=epoch_||!role_alive_[t])continue;
                role_alive_[t]=0;
                for(int q:roles_[t])if(alive_[q]){--support_[q];if(eligible(q))queue.push_back(q);}
            }
        }
        for(int p:r.potential)if(alive_[p])r.retained.push_back(p);
        return r;
    }
};
}

// 只访问预算检查点相关变量；保留完整 BFS 距离及原删除优先级。
#include <memory>

namespace atr { namespace certificate_portfolio { namespace raw_sparse_checkpoint {
namespace hf=lower_helper_frontier;
namespace ca=current_support_adapter;
struct Result {
    std::vector<int> tail,retained;
    std::size_t potential=0;
    std::uint64_t adjacency_visits=0,arc_visits=0,role_visits=0,peel_visits=0,tail_visits=0;
};
class Index {
    const hf::View& v_;
    int theta_;
    peel_envelope::Index envelope_;
    std::size_t permanent_count_=0;
    std::uint64_t epoch_=0;
    std::vector<std::uint64_t> seen_,target_,member_,broken_;
    std::vector<int> distance_,support_;
    std::vector<unsigned char> alive_;
public:
    Index(const hf::View& v,const std::vector<int>& first,int source):v_(v),theta_(source-1),
        envelope_(v.edges.size(),v.roles,first,source-1),seen_(v.edges.size()),
        target_(v.edges.size()),member_(v.edges.size()),broken_(v.roles.size()),
        distance_(v.edges.size()),support_(v.edges.size()),alive_(v.edges.size()) {
        for(std::size_t p=0;p<v.edges.size();++p) {
            permanent_count_+=bool(v.permanent[p]);
        }
    }
    int distance(int p)const {
        return seen_.at(p)==epoch_?distance_.at(p):std::numeric_limits<int>::max()/4;
    }
    Result query(const std::vector<int>& root,std::size_t budget) {
        ca::require(epoch_<std::numeric_limits<std::uint64_t>::max(),"sparse checkpoint epoch overflow");
        ++epoch_;Result out;
        const int n=v_.edges.size();
        std::vector<int> bfs;std::size_t head=0,nz=0,missing=0;
        for(int p:root) {
            ca::require(p>=0&&p<n&&v_.permanent[p]&&seen_[p]!=epoch_,"sparse checkpoint root");
            seen_[p]=epoch_;distance_[p]=0;bfs.push_back(p);++nz;
        }
        ca::require(!bfs.empty(),"sparse empty root");
        // BFS 必须整层推进，暂停后再补齐保留域的原始距离。
        auto expand=[&](bool count_targets) {
            const std::size_t end=bfs.size();
            for(;head<end;++head)for(int q:v_.adjacency[bfs[head]]) {
                if constexpr (atr::diagnostics_enabled) ++out.adjacency_visits;if(seen_[q]==epoch_)continue;
                seen_[q]=epoch_;distance_[q]=distance_[bfs[head]]+1;
                bfs.push_back(q);nz+=bool(v_.permanent[q]);
                if(count_targets&&target_[q]==epoch_) {
                    ca::require(missing>0,"sparse target underflow");--missing;
                }
            }
        };
        bool full=permanent_count_<=budget;
        if(!full) {
            while(nz<=budget&&head<bfs.size())expand(false);
            if(nz<=budget)full=true;
        }
        std::vector<int> pins;
        if(full){pins.resize(n);std::iota(pins.begin(),pins.end(),0);}
        else pins=bfs;
        auto domain=envelope_.query(pins);
        out.potential=domain.potential.size();out.retained=std::move(domain.retained);
        out.arc_visits=domain.arc_tail_visits;out.role_visits=domain.role_incidence_visits;
        out.peel_visits=domain.peel_incidence_visits;
        for(int p:out.retained)if(seen_[p]!=epoch_) {target_[p]=epoch_;++missing;}
        while(missing&&head<bfs.size())expand(true);
        ca::require(!missing||head==bfs.size(),"unfinished original distances");
        for(int p:out.retained) {
            member_[p]=epoch_;alive_[p]=1;support_[p]=envelope_.support(p);
        }
        // 在原 ID 上使用与完整尾部相同的优先级和支持度更新规则。
        using Entry=std::tuple<int,int,int,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
        auto eligible=[&](int p){return member_[p]==epoch_&&alive_[p]&&support_[p]<theta_;};
        auto schedule=[&](int p){if(eligible(p))queue.emplace(-distance(p),support_[p],v_.edges[p],p);};
        for(int p:out.retained)schedule(p);
        while(!queue.empty()) {
            const auto x=queue.top();queue.pop();const int p=std::get<3>(x);
            if(!eligible(p)||support_[p]!=std::get<1>(x))continue;
            alive_[p]=0;out.tail.push_back(p);
            for(int t:v_.incident[p]) {
                if constexpr (atr::diagnostics_enabled) ++out.tail_visits;if(broken_[t]==epoch_)continue;broken_[t]=epoch_;
                bool active=true;for(int q:v_.roles[t])if(member_[q]!=epoch_)active=false;
                if(!active)continue;
                for(int q:v_.roles[t])if(alive_[q]){--support_[q];schedule(q);}
            }
        }
        ca::require(out.tail.size()==out.retained.size(),"sparse original tail stuck");
        return out;
    }
};
}}}

// 逐 root 构造确定性删除路径；预算前缀只省去不可能产生可行候选的扫描。
#include <ctime>
namespace atr { namespace certificate_portfolio { namespace raw_prefix_order {
namespace rr=current_raw_retention;
namespace bp=helper_prefix_batch;
namespace hf=lower_helper_frontier;
inline bool enabled=false;
inline bool sparse_domain=false,sparse_scan=false;
inline std::size_t budget=0,tail_size=0;
struct Work {
    std::size_t calls=0,roots=0,first_original=0,incomplete_models=0;
    std::size_t batched_roots=0,removed=0,heap_positions=0,full_positions=0;
};
inline Work work;
struct SparseWork {
    std::uint64_t queries=0,full=0,potential=0,retained=0,adjacency=0,arcs=0,roles=0,peel=0,tail=0;
    std::clock_t index_ticks=0,query_ticks=0;
};
inline SparseWork sparse_work;
inline hf::View view(const canonical_detail::CertificateModel& m,
                     std::vector<std::vector<int>> adjacency,
                     std::vector<std::vector<int>> roots) {
    hf::View v;v.edges=m.core_edges;v.adjacency=std::move(adjacency);v.roots=std::move(roots);
    v.incident=m.incident_triangles;v.support.assign(v.edges.size(),0);
    v.permanent.assign(v.edges.size(),0);
    for(const auto& t:m.triangles) {v.roles.push_back(t.core_positions);
        for(int p:t.core_positions)++v.support.at(p);}
    for(std::size_t p=0;p<v.edges.size();++p)v.permanent[p]=v.support[p]<m.target_k-2;
    return v;
}
template<class EmitOrder>
void enumerate(const canonical_detail::CertificateModel& model,EmitOrder emit,bool helper_anchors=false) {
    if constexpr (atr::diagnostics_enabled) ++work.calls;
    if(!enabled) {
        rr::enumerate_frontier_component_orders(model,[&](const auto& roots,const auto& order){
            tail_size=order.size();emit(roots,order);
        });return;
    }
    current_support_adapter::require(rr::stream_frontier_orders,"prefix requires no-history mode");
    auto adjacency=rooted_detail::core_adjacency(model);
    auto roots=rooted_detail::initial_frontier_components(model,adjacency);
    if(roots.empty())return;
    // 首条完整路径也是稀疏检查点的基准；不完整模型仍沿用原跳过规则。
    auto first=rooted_detail::peeling_order(model,
        rooted_detail::distances_from_roots(adjacency,roots.front()));
    if(first.size()!=model.core_edges.size()){if constexpr (atr::diagnostics_enabled) ++work.incomplete_models;return;}
    auto v=view(model,std::move(adjacency),std::move(roots));
    const auto nz=std::count(v.permanent.begin(),v.permanent.end(),1);
    std::unique_ptr<raw_sparse_checkpoint::Index> index;
    // EH-minus can repair old permanently-deficient core edges. The old
    // prefix budget bound is therefore invalid for helper-assisted candidates.
    // Keep their exact original full order; suffix scanning uses the safe
    // augmented-support budget bound instead.
    if(!helper_anchors&&sparse_domain&&v.roots.size()>1&&std::size_t(nz)>budget) {
        const auto tick=atr::diagnostic_clock();
        index=std::make_unique<raw_sparse_checkpoint::Index>(v,first,model.source_k);
        if constexpr (atr::diagnostics_enabled) sparse_work.index_ticks+=atr::diagnostic_clock()-tick;
    }
    // 保持 root 原有顺序；首组用完整路径，后续组可复用预算检查点。
    for(std::size_t j=0;j<v.roots.size();++j) {
        const auto& root=v.roots[j];std::vector<int> order;
        if(j==0) {order=std::move(first);if constexpr (atr::diagnostics_enabled) ++work.first_original;tail_size=v.edges.size();}
        else if(helper_anchors||std::size_t(nz)<=budget) {
            order=rooted_detail::peeling_order(model,
                rooted_detail::distances_from_roots(v.adjacency,root));
            tail_size=order.size();
        } else {
            std::vector<int> rest;
            if(sparse_domain) {
                const auto tick=atr::diagnostic_clock();auto state=index->query(root,budget);
                if constexpr (atr::diagnostics_enabled) sparse_work.query_ticks+=atr::diagnostic_clock()-tick;
                if constexpr (atr::diagnostics_enabled) { ++sparse_work.queries;sparse_work.full+=v.edges.size(); }
                if constexpr (atr::diagnostics_enabled) { sparse_work.potential+=state.potential;sparse_work.retained+=state.retained.size(); }
                if constexpr (atr::diagnostics_enabled) { sparse_work.adjacency+=state.adjacency_visits;sparse_work.arcs+=state.arc_visits; }
                if constexpr (atr::diagnostics_enabled) { sparse_work.roles+=state.role_visits;sparse_work.peel+=state.peel_visits; }
                if constexpr (atr::diagnostics_enabled) sparse_work.tail+=state.tail_visits;rest=std::move(state.tail);
                if(!sparse_scan) {
                    std::vector<unsigned char> alive(v.edges.size(),0);
                    for(int p:rest)alive[p]=1;
                    order.reserve(v.edges.size());
                    for(std::size_t p=0;p<v.edges.size();++p)if(!alive[p])order.push_back(p);
                }
            } else {
                auto state=bp::cut(model.source_k,v,root,budget);
                if(!sparse_scan) {
                    order.reserve(v.edges.size());
                    for(std::size_t p=0;p<v.edges.size();++p)if(!state.alive[p])order.push_back(p);
                }
                rest=bp::tail(model.source_k,v,std::move(state));
            }
            tail_size=rest.size();if constexpr (atr::diagnostics_enabled) { ++work.batched_roots;work.removed+=v.edges.size()-tail_size; }
            order.insert(order.end(),rest.begin(),rest.end());
        }
        current_support_adapter::require(order.size()==(sparse_scan?tail_size:v.edges.size()),"prefix scan domain");
        if constexpr (atr::diagnostics_enabled) { ++work.roots;work.full_positions+=v.edges.size();work.heap_positions+=tail_size; }
        std::vector<int> edges;for(int p:root)edges.push_back(v.edges.at(p));
        std::sort(edges.begin(),edges.end());emit(edges,order);
    }
}
}}}
