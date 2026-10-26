#pragma once

// 当前状态模型：先定义模型与后缀扫描器，再由当前 trussness 构建模型和 root 视图。
// 高层支撑的旧 anchor 依赖随证书一起维护；密集与稀疏扫描保留各自状态和清理边界。

// 第一部分：沿给定删除顺序扫描后缀，输出其新增收益与必需旧 anchor。
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include "exchange/certificates/CertificatePortfolioBound.h"
#include "common/AnchorReplacement.h"
#include "common/OrderedPositionBitmap.h"

namespace atr { namespace certificate_portfolio { namespace current_support_adapter {

inline void require(bool condition,const char* message) {
    if(!condition) throw std::invalid_argument(message);
}
template<class T> inline bool ordered_unique(const std::vector<T>& v) {
    return std::is_sorted(v.begin(),v.end()) && std::adjacent_find(v.begin(),v.end())==v.end();
}
struct Role {
    std::vector<int> positions;
    std::vector<int> required_incumbents;
    std::vector<int> required_helpers; // New low anchors; never deletion variables.
};
struct Model {
    int source=0,component_id=-1;
    int core_seed=-1; bool extended=false;
    std::vector<int> core_edges; // Fixed old partition; helpers never merge partitions.
    std::vector<int> edges; // Exactly the old EH partition.
    std::vector<int> helpers;
    std::vector<Role> roles;
};

inline anchor_replacement::Index replacement_index(const Model& model) {
    std::vector<anchor_replacement::Triangle> triangles;
    triangles.reserve(model.roles.size());
    for(const auto&r:model.roles)triangles.push_back({r.positions,r.required_helpers,r.required_incumbents});
    return anchor_replacement::Index(model.edges,model.source-1,std::move(triangles));
}
inline Model original_support(const Model& model) {
    Model out=model;out.helpers.clear();out.extended=false;
    out.roles.erase(std::remove_if(out.roles.begin(),out.roles.end(),
        [](const Role& r){return !r.required_helpers.empty();}),out.roles.end());
    return out;
}

struct SparseScanWork {
    std::uint64_t calls=0,index_vertices=0,index_roles=0,validated=0,initialization_incidence_visits=0,initialized_roles=0;
};
inline SparseScanWork sparse_scan_work;
// 观察值借用当前模型和扫描状态，只能在同步回调期间使用。
class Prepared {
    const Model& model_;
    std::vector<int> anchors_;
    std::vector<long long> credit_, uplift_;
    std::vector<std::vector<int>> incident_;
    std::vector<std::vector<std::uint64_t>> role_masks_;
    std::vector<std::vector<int>> role_helpers_;
    std::vector<long long> helper_credit_;
    std::size_t words_=0;

    // 用轮次标记重置模型内稀疏工作区，未访问位置不必逐一清零。
    struct SparseScratch {
        bool initialized=false,busy=false;
        std::uint64_t epoch=0;
        std::vector<std::uint64_t> node_seen,role_seen,helper_seen;
        std::vector<int> support,pending;
        std::vector<unsigned char> alive,tagged,follower;
    };
    mutable SparseScratch sparse_;
    // 合法路径中每个变量只加入一次、提升为 follower 至多一次，因此可只记数量。
    class Cardinality {
        std::size_t count_=0;
    public:
        void insert(int) {++count_;}
        void erase(int) {require(count_>0,"empty incoming cardinality");--count_;}
        std::size_t size() const {return count_;}
        bool empty() const {return count_==0;}
    };
public:
    Prepared(const Graph& graph,const std::vector<int>& anchors,
             const std::vector<int>& current,const Model& model)
        :model_(model),anchors_(anchors),credit_(model.edges.size()),uplift_(model.edges.size()),
         incident_(model.edges.size()),words_((anchors.size()+63)/64) {
        require(graph.m>=0 && graph.trussness.size()==static_cast<std::size_t>(graph.m)
                && current.size()==static_cast<std::size_t>(graph.m),"height dimensions");
        require(model.source>=2 && model.source<std::numeric_limits<int>::max(),"source range");
        require(ordered_unique(anchors_) && ordered_unique(model.edges),"identities must be sorted unique");
        for(int a:anchors_) require(a>=0 && a<graph.m,"incumbent outside graph");
        for(std::size_t p=0;p<model.edges.size();++p) {
            int e=model.edges[p];
            require(e>=0 && e<graph.m && !std::binary_search(anchors_.begin(),anchors_.end(),e),"variable outside ordinary domain");
            require(current[e]<=model.source && graph.trussness[e]>=2 && graph.trussness[e]<=current[e],"wrong variable heights");
            uplift_[p]=static_cast<long long>(model.source)+1-current[e];
            credit_[p]=static_cast<long long>(current[e])-graph.trussness[e];
        }
        require(ordered_unique(model.helpers),"helper identities");
        helper_credit_.reserve(model.helpers.size());
        for(int e:model.helpers) {
            require(e>=0&&e<graph.m&&!std::binary_search(anchors_.begin(),anchors_.end(),e)
                &&!std::binary_search(model.edges.begin(),model.edges.end(),e)
                &&current[e]<model.source,"helper must be a lower ordinary boundary edge");
            helper_credit_.push_back(static_cast<long long>(current[e])-graph.trussness[e]);
        }
        role_masks_.reserve(model.roles.size());
        for(std::size_t t=0;t<model.roles.size();++t) {
            const auto& role=model.roles[t];
            require(!role.positions.empty() && role.positions.size()<=3 && ordered_unique(role.positions),"invalid role variables");
            for(int p:role.positions) {
                require(p>=0 && static_cast<std::size_t>(p)<model.edges.size(),"role position outside model");
                incident_[p].push_back(static_cast<int>(t));
            }
            require(ordered_unique(role.required_incumbents),"invalid required identities");
            std::vector<std::uint64_t> mask(words_,0);
            for(int a:role.required_incumbents) {
                auto it=std::lower_bound(anchors_.begin(),anchors_.end(),a);
                require(it!=anchors_.end() && *it==a,"required edge is not incumbent");
                std::size_t j=it-anchors_.begin();mask[j/64]|=std::uint64_t{1}<<(j%64);
            }
            role_masks_.push_back(std::move(mask));
            require(ordered_unique(role.required_helpers),"helper role identities");
            std::vector<int> helpers;
            for(int e:role.required_helpers) {
                const auto it=std::lower_bound(model.helpers.begin(),model.helpers.end(),e);
                require(it!=model.helpers.end()&&*it==e,"unknown helper");
                helpers.push_back(int(it-model.helpers.begin()));
            }
            role_helpers_.push_back(std::move(helpers));
        }
    }
    // 预算同时扣除新 anchor 和证书必须保留的旧 anchor。
    template<class Membership,class FollowerMembership=Membership,bool Positions=false> struct ObservationView {
        static constexpr bool incoming_positions=Positions;
        const Prepared& owner;
        const Membership& incoming;
        const FollowerMembership& followers;
        const std::vector<std::uint64_t>& required_mask;
        std::size_t active_count,required_count;
        long long addition_credit, follower_uplift;
        const std::vector<int>& new_helpers;
        std::size_t helper_count;
        const std::vector<int>& support;
        bool budget_feasible() const {
            return !followers.empty() && !incoming.empty()
                && incoming.size()+required_count<=owner.anchors_.size();
        }
        std::vector<int> required() const {
            std::vector<int> result;result.reserve(required_count);
            for(std::size_t w=0;w<required_mask.size();++w) {
                auto bits=required_mask[w];
                while(bits) {
                    const unsigned j=__builtin_ctzll(bits);
                    result.push_back(owner.anchors_.at(w*64+j));bits&=bits-1;
                }
            }
            return result;
        }
        template<class M=Membership,
                 std::enable_if_t<std::is_same<M,std::set<int>>::value
                     && std::is_same<FollowerMembership,std::set<int>>::value && !Positions,int> =0>
        CertificateAction action() const {
            CertificateAction a;a.component_id=owner.model_.component_id;
            a.source_trussness=owner.model_.source;
            const auto d=required();a.boundary_anchors.reserve(incoming.size()+d.size());
            std::set_union(incoming.begin(),incoming.end(),d.begin(),d.end(),
                           std::back_inserter(a.boundary_anchors));
            a.followers.assign(followers.begin(),followers.end());return a;
        }
    };

    // 观察回调消费后缀；稀疏物理工作量单独记录。
    template<class Observe> void scan(const std::vector<int>& order,Observe observe) const {
        scan_impl<std::set<int>>(order,observe);
    }
    template<class Observe> void scan_counts(const std::vector<int>& order,Observe observe) const {
        scan_impl<Cardinality>(order,observe);
    }
    template<class Observe> void scan_sparse(const std::vector<int>& order,Observe observe) const {
        scan_sparse_impl<std::set<int>>(order,observe);
    }
    template<class Observe> void scan_sparse_counts(const std::vector<int>& order,Observe observe) const {
        scan_sparse_impl<Cardinality>(order,observe);
    }
    // Auxiliary scoring consumes incoming IDs, but only the follower count.
    // Reconstruction keeps using scan()/scan_sparse() and their full sets.
    template<class Observe> void scan_helper_inputs(const std::vector<int>& order,Observe observe) const {
        scan_impl<std::set<int>,Observe,Cardinality>(order,observe);
    }
    template<class Observe> void scan_sparse_helper_inputs(const std::vector<int>& order,Observe observe) const {
        scan_sparse_impl<std::set<int>,Observe,Cardinality>(order,observe);
    }
    // Core-only auxiliary scans already know positions. Enumerating them in
    // ascending order is identical to enumerating the sorted unique edge IDs.
    template<class Observe> void scan_helper_positions(const std::vector<int>& order,Observe observe) const {
        require(model_.helpers.empty(),"position input requires core-only support model");
        if(model_.edges.size()<=anchor_replacement::OrderedPositionBitmap::capacity)
            scan_impl<anchor_replacement::OrderedPositionBitmap,Observe,Cardinality,true>(order,observe);
        else scan_impl<std::set<int>,Observe,Cardinality,true>(order,observe);
    }
    template<class Observe> void scan_sparse_helper_positions(const std::vector<int>& order,Observe observe) const {
        require(model_.helpers.empty(),"position input requires core-only support model");
        if(model_.edges.size()<=anchor_replacement::OrderedPositionBitmap::capacity)
            scan_sparse_impl<anchor_replacement::OrderedPositionBitmap,Observe,Cardinality,true>(order,observe);
        else scan_sparse_impl<std::set<int>,Observe,Cardinality,true>(order,observe);
    }
private:
    // 反向加入删除序列即可逐个得到后缀；这里只计算状态，不选择候选。
    template<class Membership,class Observe,class FollowerMembership=Membership,bool Positions=false>
    void scan_impl(const std::vector<int>& order,Observe& observe) const {
        const std::size_t n=model_.edges.size(),r=model_.roles.size();
        require(order.size()==n,"incomplete order");
        std::vector<unsigned char> seen(n,0);
        for(int p:order) {
            require(p>=0 && static_cast<std::size_t>(p)<n && !seen[p],"order not permutation");seen[p]=1;
        }
        const int theta=model_.source-1;
        std::vector<int> support(n,0),pending;pending.reserve(r);
        for(const auto& role:model_.roles)pending.push_back(static_cast<int>(role.positions.size()));
        std::vector<unsigned char> alive(r,0),tagged(r,0),follower(n,0);
        std::vector<std::uint64_t> required_mask(words_,0);
        Membership incoming;FollowerMembership followers;std::size_t required_count=0,active_count=0,helper_count=0;
        long long credit=0,uplift=0;std::vector<int> new_helpers;
        std::vector<unsigned char> helper_seen(model_.helpers.size(),0);
        auto attach=[&](int t) {
            if(tagged[t])return;
            tagged[t]=1;
            for(int j:role_helpers_[t])if(!helper_seen[j]) {
                helper_seen[j]=1;const int e=model_.helpers[j];
                incoming.insert(e);credit+=helper_credit_[j];++helper_count;new_helpers.push_back(e);
            }
            for(std::size_t w=0;w<words_;++w) {
                const auto added=role_masks_[t][w]&~required_mask[w];
                required_count+=__builtin_popcountll(added);
                required_mask[w]|=role_masks_[t][w];
            }
        };
        auto report=[&]() {observe(ObservationView<Membership,FollowerMembership,Positions>{*this,incoming,followers,required_mask,
            active_count,required_count,credit,uplift,new_helpers,helper_count,support});};
        report();
        for(auto it=order.rbegin();it!=order.rend();++it) {
            new_helpers.clear();++active_count;
            const int p=*it;incoming.insert(Positions?p:model_.edges[p]);credit+=credit_[p];
            for(int t:incident_[p]) {
                
                if(--pending[t]!=0)continue;
                alive[t]=1;
                for(int v:model_.roles[t].positions) {
                    if(follower[v])attach(t);
                    if(++support[v]!=theta)continue;
                    follower[v]=1;incoming.erase(Positions?v:model_.edges[v]);followers.insert(model_.edges[v]);
                    credit-=credit_[v];uplift+=uplift_[v];
                    for(int u:incident_[v]) {
                        if(alive[u])attach(u);
                    }
                }
            }
            report();
        }
    }
    template<class Membership,class Observe,class FollowerMembership=Membership,bool Positions=false>
    void scan_sparse_impl(const std::vector<int>& order,Observe& observe) const {
        const std::size_t n=model_.edges.size(),r=model_.roles.size();
        auto& s=sparse_;
        require(!s.busy,"reentrant sparse scan");
        require(s.epoch<std::numeric_limits<std::uint64_t>::max(),"sparse scan epoch overflow");
        struct Guard {bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}};
        Guard guard(s.busy);
        if(!s.initialized) {
            s.node_seen.assign(n,0);s.role_seen.assign(r,0);s.support.resize(n);
            s.pending.resize(r);s.alive.resize(r);s.tagged.resize(r);s.follower.resize(n);
            s.helper_seen.assign(model_.helpers.size(),0);
            s.initialized=true;
            if constexpr (atr::diagnostics_enabled) { sparse_scan_work.index_vertices+=n;sparse_scan_work.index_roles+=r; }
        }
        ++s.epoch;if constexpr (atr::diagnostics_enabled) ++sparse_scan_work.calls;
        auto& support=s.support;auto& pending=s.pending;
        auto& alive=s.alive;auto& tagged=s.tagged;auto& follower=s.follower;
        for(int p:order) {
            require(p>=0 && static_cast<std::size_t>(p)<n && s.node_seen[p]!=s.epoch,
                    "sparse order not injective");
            s.node_seen[p]=s.epoch;support[p]=0;follower[p]=0;if constexpr (atr::diagnostics_enabled) ++sparse_scan_work.validated;
        }
        const int theta=model_.source-1;
        std::vector<std::uint64_t> required_mask(words_,0);
        Membership incoming;FollowerMembership followers;std::size_t required_count=0,active_count=0,helper_count=0;
        long long credit=0,uplift=0;std::vector<int> new_helpers;
        auto attach=[&](int t) {
            if(tagged[t])return;
            tagged[t]=1;
            for(int j:role_helpers_[t])if(s.helper_seen[j]!=s.epoch) {
                s.helper_seen[j]=s.epoch;const int e=model_.helpers[j];
                incoming.insert(e);credit+=helper_credit_[j];++helper_count;new_helpers.push_back(e);
            }
            for(std::size_t w=0;w<words_;++w) {
                const auto added=role_masks_[t][w]&~required_mask[w];
                required_count+=__builtin_popcountll(added);
                required_mask[w]|=role_masks_[t][w];
            }
        };
        auto report=[&]() {observe(ObservationView<Membership,FollowerMembership,Positions>{*this,incoming,followers,required_mask,
            active_count,required_count,credit,uplift,new_helpers,helper_count,support});};
        report();
        for(auto it=order.rbegin();it!=order.rend();++it) {
            new_helpers.clear();++active_count;
            const int p=*it;incoming.insert(Positions?p:model_.edges[p]);credit+=credit_[p];
            for(int t:incident_[p]) {
                if constexpr (atr::diagnostics_enabled) ++sparse_scan_work.initialization_incidence_visits;
                if(s.role_seen[t]==s.epoch)continue;
                s.role_seen[t]=s.epoch;pending[t]=model_.roles[t].positions.size();
                alive[t]=0;tagged[t]=0;if constexpr (atr::diagnostics_enabled) ++sparse_scan_work.initialized_roles;
            }
            for(int t:incident_[p]) {
                
                require(pending[t]>0,"sparse repeated role incidence");
                if(--pending[t]!=0)continue;
                alive[t]=1;
                for(int v:model_.roles[t].positions) {
                    if(follower[v])attach(t);
                    if(++support[v]!=theta)continue;
                    follower[v]=1;incoming.erase(Positions?v:model_.edges[v]);followers.insert(model_.edges[v]);
                    credit-=credit_[v];uplift+=uplift_[v];
                    for(int u:incident_[v]) {
                        
                        require(s.role_seen[u]==s.epoch,"uninitialized promoted-vertex role");
                        if(alive[u])attach(u);
                    }
                }
            }
            report();
        }
    }
};
}}}

// 第二部分：按当前 truss 层构造变量模型，查询高层支撑依赖，并转换为 root 视图。
#include <array>
#include <functional>
#include <map>
#include <numeric>
#include <tuple>

namespace atr { namespace certificate_portfolio { namespace current_support_native {
using Mask=std::vector<std::uint64_t>;
using Query=std::pair<int,int>; // 边 ID、目标层
using Triangle=std::array<int,3>;
using current_support_adapter::require;
struct Event {int kind,e,f,lo,hi;}; // 0：合并支撑分量；1：加入旧 anchor 标签
struct Label {int minimum,size;Mask mask;};
struct IndexStats {std::size_t events=0,queries=0,placements=0,changes=0,undos=0,peak_history=0;};
struct IndexResult {std::map<Query,Label> labels;IndexStats stats;};
inline std::vector<int> decode(const Mask& mask,const std::vector<int>& A) {
    std::vector<int> result;
    for(std::size_t w=0;w<mask.size();++w) {
        auto bits=mask[w];while(bits){unsigned j=__builtin_ctzll(bits);result.push_back(A.at(w*64+j));bits&=bits-1;}
    }
    return result;
}

// 区间树分配生效层；回滚并查集使每次查询只看到该层的支撑和依赖。
inline IndexResult index(int m,const std::vector<int>& A,const std::vector<Event>& events,
                         std::vector<Query> queries) {
    require(m>=0 && current_support_adapter::ordered_unique(A),"invalid index dimensions/anchors");
    std::vector<int> apos(m,-1);
    for(std::size_t j=0;j<A.size();++j){require(A[j]>=0&&A[j]<m,"anchor outside index");apos[A[j]]=j;}
    for(const auto& e:events) {
        require((e.kind==0||e.kind==1)&&e.lo<=e.hi&&e.e>=0&&e.e<m&&apos[e.e]<0,"invalid event");
        require(e.f>=0&&e.f<m&&(e.kind?apos[e.f]>=0:apos[e.f]<0),"invalid event co-side");
    }
    std::sort(queries.begin(),queries.end());queries.erase(std::unique(queries.begin(),queries.end()),queries.end());
    IndexResult out;if constexpr (atr::diagnostics_enabled) { out.stats.events=events.size();out.stats.queries=queries.size(); }
    for(const auto& q:queries)require(q.first>=0&&q.first<m&&apos[q.first]<0,"invalid query");
    if(queries.empty())return out;
    std::vector<int>levels;for(const auto&q:queries)levels.push_back(q.second);
    std::sort(levels.begin(),levels.end());levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    const int L=levels.size();const std::size_t W=(A.size()+63)/64;
    std::vector<std::vector<int>>tree(4*L),buckets(L);
    for(const auto&q:queries)buckets[std::lower_bound(levels.begin(),levels.end(),q.second)-levels.begin()].push_back(q.first);
    std::function<void(int,int,int,int,int,int)>insert=[&](int node,int lo,int hi,int left,int right,int e) {
        if(left<=lo && hi<=right){tree[node].push_back(e);if constexpr (atr::diagnostics_enabled) ++out.stats.placements;return;}
        const int mid=lo+(hi-lo)/2;
        if(left<mid)insert(node*2,lo,mid,left,right,e);
        if(mid<right)insert(node*2+1,mid,hi,left,right,e);
    };
    for(std::size_t j=0;j<events.size();++j) {
        int left=std::lower_bound(levels.begin(),levels.end(),events[j].lo)-levels.begin();
        int right=std::upper_bound(levels.begin(),levels.end(),events[j].hi)-levels.begin();
        if(left<right)insert(1,0,L,left,right,j);
    }
    std::vector<int>parent(m),size(m,1),minimum(m);std::iota(parent.begin(),parent.end(),0);minimum=parent;
    std::vector<Mask>masks(m,Mask(W,0));
    struct Undo{int root,child,old_size,old_minimum;Mask old_mask;};std::vector<Undo>history;
    // 此处不压缩路径，使每次修改都能由合并记录完整撤回。
    auto find=[&](int e){while(parent[e]!=e)e=parent[e];return e;};
    auto apply=[&](const Event&e){
        int root=find(e.e);
        if(e.kind) {
            const int j=apos[e.f];auto bit=std::uint64_t{1}<<(j%64);
            if(masks[root][j/64]&bit)return;
            history.push_back({root,-1,0,0,masks[root]});masks[root][j/64]|=bit;
        }else {
            int other=find(e.f);if(root==other)return;
            if(size[root]<size[other])std::swap(root,other);
            history.push_back({root,other,size[root],minimum[root],masks[root]});
            parent[other]=root;size[root]+=size[other];minimum[root]=std::min(minimum[root],minimum[other]);
            for(std::size_t w=0;w<W;++w)masks[root][w]|=masks[other][w];
        }
        if constexpr (atr::diagnostics_enabled) { ++out.stats.changes;out.stats.peak_history=std::max(out.stats.peak_history,history.size()); }
    };
    std::function<void(int,int,int)>visit=[&](int node,int lo,int hi){
        const auto mark=history.size();for(int j:tree[node])apply(events[j]);
        if(hi-lo==1)for(int e:buckets[lo]){int root=find(e);out.labels.emplace(Query{e,levels[lo]},Label{minimum[root],size[root],masks[root]});}
        else{const int mid=lo+(hi-lo)/2;visit(node*2,lo,mid);visit(node*2+1,mid,hi);}
        while(history.size()>mark){auto u=std::move(history.back());history.pop_back();masks[u.root]=std::move(u.old_mask);
            if(u.child>=0){parent[u.child]=u.child;size[u.root]=u.old_size;minimum[u.root]=u.old_minimum;}if constexpr (atr::diagnostics_enabled) ++out.stats.undos;}
    };
    visit(1,0,L);
#if ATR_DIAGNOSTICS
    // 验证整棵树遍历后恢复空状态，防止依赖标签跨层泄漏。
    require(history.empty()&&out.stats.undos==out.stats.changes,"rollback history mismatch");
    for(int e=0;e<m;++e){require(parent[e]==e&&size[e]==1&&minimum[e]==e,"rollback structure mismatch");
        for(auto word:masks[e])require(word==0,"rollback tag mismatch");}
#endif
    return out;
}

struct BuildResult {
    std::vector<current_support_adapter::Model> models;
    IndexResult high;
    std::size_t triangles=0,roles=0,legacy_excluded_roles=0,raw_queries=0,required_id_entries=0;
};
inline BuildResult build_legacy(const Graph& g,const std::vector<int>& A,const std::vector<int>& h,
                          const std::vector<Triangle>& triangles) {
    const int m=g.m;require(m>=0&&g.trussness.size()==static_cast<std::size_t>(m)&&h.size()==static_cast<std::size_t>(m),"build dimensions");
    require(current_support_adapter::ordered_unique(A),"build anchors must be sorted unique");
    std::vector<int>apos(m,-1),parent(m),size(m,1);std::iota(parent.begin(),parent.end(),0);
    for(std::size_t j=0;j<A.size();++j){require(A[j]>=0&&A[j]<m,"build anchor range");apos[A[j]]=j;}
    for(int e=0;e<m;++e) {
        require(g.trussness[e]>=2&&g.trussness[e]<std::numeric_limits<int>::max(),"baseline range");
        if(apos[e]<0)require(h[e]>=g.trussness[e]&&h[e]<std::numeric_limits<int>::max(),"ordinary current range");
    }
    auto find=[&](int e){while(parent[e]!=e){parent[e]=parent[parent[e]];e=parent[e];}return e;};
    auto join=[&](int e,int f){e=find(e);f=find(f);if(e!=f){if(size[e]<size[f])std::swap(e,f);parent[f]=e;size[e]+=size[f];}};
    std::vector<Event>events;std::vector<Query>queries;BuildResult out;out.triangles=triangles.size();
    // 每个三角形至多三条普通边，复用小缓冲，事件仍按原顺序写出。
    std::vector<int> ordinary;ordinary.reserve(3);
    for(const auto&t:triangles) {
        require(t[0]>=0&&t[0]<m&&t[1]>=0&&t[1]<m&&t[2]>=0&&t[2]<m&&t[0]!=t[1]&&t[0]!=t[2]&&t[1]!=t[2],"invalid triangle");
        ordinary.clear();int k=std::numeric_limits<int>::max();
        for(int e:t)if(apos[e]<0){ordinary.push_back(e);k=std::min(k,h[e]);}
        if(ordinary.empty())continue;
        for(std::size_t i=0;i<ordinary.size();++i)for(std::size_t j=i+1;j<ordinary.size();++j) {
            const int e=ordinary[i],f=ordinary[j],lo=std::max(g.trussness[e],g.trussness[f])+1;
            if(lo<=k)events.push_back({0,e,f,lo,k});
        }
        for(int e:ordinary)for(int a:t)if(apos[a]>=0) {
            const int lo=std::max(g.trussness[e],g.trussness[a])+1;if(lo<=k)events.push_back({1,e,a,lo,k});
        }
        int first=-1;bool indirect=false;
        for(int e:ordinary)if(h[e]==k){if(first<0)first=e;else join(first,e);}
        else if(g.trussness[e]<k+1){queries.emplace_back(e,k+1);++out.raw_queries;indirect=true;}
        ++out.roles;out.legacy_excluded_roles+=indirect;
    }
    require(events.size()<=3*triangles.size()&&out.raw_queries<=2*triangles.size(),"event/query bound");
    out.high=index(m,A,events,std::move(queries));
    std::map<int,std::vector<int>>groups;
    for(int e=0;e<m;++e)if(apos[e]<0)groups[find(e)].push_back(e);
    for(auto& group:groups){current_support_adapter::Model model;model.edges=std::move(group.second);
        model.source=h[model.edges.front()];out.models.push_back(std::move(model));}
    std::sort(out.models.begin(),out.models.end(),[](const auto&a,const auto&b){return std::tie(a.source,a.edges.front())<std::tie(b.source,b.edges.front());});
    std::vector<int>owner(m,-1),position(m,-1);
    for(std::size_t j=0;j<out.models.size();++j){auto&model=out.models[j];model.component_id=j;
        for(std::size_t p=0;p<model.edges.size();++p){int e=model.edges[p];owner[e]=j;position[e]=p;}}
    const std::size_t W=(A.size()+63)/64;Mask required(W,0);
    for(const auto&t:triangles){int k=std::numeric_limits<int>::max();for(int e:t)if(apos[e]<0)k=std::min(k,h[e]);
        if(k==std::numeric_limits<int>::max())continue;
        current_support_adapter::Role role;int component=-1;
        std::fill(required.begin(),required.end(),0); // decode 会复制结果，下一三角形可复用此位集。
        for(int e:t) {
            if(apos[e]>=0){if(g.trussness[e]<k+1)required[apos[e]/64]|=std::uint64_t{1}<<(apos[e]%64);}
            else if(h[e]==k){role.positions.push_back(position[e]);if(component<0)component=owner[e];else require(component==owner[e],"role splits components");}
            else if(g.trussness[e]<k+1){const auto&mask=out.high.labels.at({e,k+1}).mask;for(std::size_t w=0;w<W;++w)required[w]|=mask[w];}
        }
        std::sort(role.positions.begin(),role.positions.end());role.required_incumbents=decode(required,A);
        out.required_id_entries+=role.required_incumbents.size();out.models.at(component).roles.push_back(std::move(role));
    }
    return out;
}


// Keep the original current-state partition exactly. Only triangle-minimum
// ordinary edges are joined, as in build_legacy. Attach lower helpers locally;
// they only support suffix certificates as paid anchors, never as path vertices.
// There is exactly one augmented candidate model per old partition.
inline BuildResult build_fixed_partition_ehminus(const Graph& g,const std::vector<int>& A,
        const std::vector<int>& h,const std::vector<Triangle>& triangles) {
    const int m=g.m;
    require(h.size()==std::size_t(m)&&g.trussness.size()==std::size_t(m),"expanded dimensions");
    require(current_support_adapter::ordered_unique(A),"expanded anchor order");
    std::vector<int> apos(m,-1),parent(m),sizes(m,1);
    std::iota(parent.begin(),parent.end(),0);
    for(std::size_t j=0;j<A.size();++j) {
        require(A[j]>=0&&A[j]<m,"expanded anchor range");apos[A[j]]=j;
    }
    for(int e=0;e<m;++e)if(apos[e]<0)
        require(g.trussness[e]>=2&&h[e]>=g.trussness[e]&&h[e]<std::numeric_limits<int>::max(),"expanded heights");
    const auto find=[&](int e){while(parent[e]!=e){parent[e]=parent[parent[e]];e=parent[e];}return e;};
    const auto join=[&](int e,int f){e=find(e);f=find(f);if(e!=f){if(sizes[e]<sizes[f])std::swap(e,f);parent[f]=e;sizes[e]+=sizes[f];}};
    std::vector<Event> events;
    std::vector<int> ordinary;ordinary.reserve(3);
    for(const auto& t:triangles) {
        ordinary.clear();int low=std::numeric_limits<int>::max();
        for(int e:t)if(apos[e]<0){ordinary.push_back(e);low=std::min(low,h[e]);}
        int first_minimum=-1;
        for(int e:ordinary)if(h[e]==low) {
            if(first_minimum<0)first_minimum=e;else join(first_minimum,e);
        }
        for(std::size_t i=0;i<ordinary.size();++i)for(std::size_t j=i+1;j<ordinary.size();++j) {
            const int e=ordinary[i],f=ordinary[j];
            const int lo=std::max(g.trussness[e],g.trussness[f])+1;
            if(lo<=low)events.push_back({0,e,f,lo,low});
        }
        for(int e:ordinary)for(int a:t)if(apos[a]>=0) {
            const int lo=std::max(g.trussness[e],g.trussness[a])+1;
            if(lo<=low)events.push_back({1,e,a,lo,low});
        }
    }
    std::map<int,std::vector<int>> grouped;
    for(int e=0;e<m;++e)if(apos[e]<0)grouped[find(e)].push_back(e);
    std::vector<std::vector<int>> cores;
    for(auto& item:grouped)cores.push_back(std::move(item.second));
    std::sort(cores.begin(),cores.end(),[&](const auto& a,const auto& b){
        return std::make_pair(h[a.front()],a.front())<std::make_pair(h[b.front()],b.front());
    });
    BuildResult out;out.triangles=triangles.size();
    struct Pending {std::size_t model,role;std::vector<Query> high;};
    std::vector<Pending> pending;std::vector<Query> queries;
    // 标记表只初始化一次；每个模型仅写入其局部边界，允许多个模型共享低层边。
    std::vector<std::size_t> boundary_mark(m,0),variable_mark(m,0),helper_mark(m,0);
    std::vector<int> position(m,-1);
    std::size_t boundary_epoch=0,variable_epoch=0;
    const std::size_t words=(A.size()+63)/64;
    for(const auto& core:cores) {
        const int source=h[core.front()],target=source+1;
        require(++boundary_epoch!=0,"expanded boundary epoch");
        std::vector<int> boundary;
        const auto add_boundary=[&](int e){
            if(boundary_mark[e]!=boundary_epoch){boundary_mark[e]=boundary_epoch;boundary.push_back(e);}
        };
        for(int e:core) {
            require(h[e]==source,"mixed core heights");add_boundary(e);
            for(const auto& sides:g.triangle_sides[e]){add_boundary(sides.first);add_boundary(sides.second);}
        }
        std::sort(boundary.begin(),boundary.end());
        std::vector<int> lower;
        for(int e:boundary)if(apos[e]<0&&h[e]<source)lower.push_back(e);
        {
            current_support_adapter::Model model;
            model.source=source;model.component_id=out.models.size();
            model.core_seed=core.front();model.core_edges=core;model.extended=!lower.empty();
            model.edges=core;model.helpers=lower;
            require(++variable_epoch!=0,"expanded variable epoch");
            for(std::size_t p=0;p<model.edges.size();++p){const int e=model.edges[p];variable_mark[e]=variable_epoch;position[e]=p;}
            for(int e:lower)helper_mark[e]=variable_epoch;
            for(int e:model.edges)for(const auto& sides:g.triangle_sides[e]) {
                const Triangle t{e,sides.first,sides.second};
                bool usable=true;int first=e;
                for(int x:t) {
                    if(boundary_mark[x]!=boundary_epoch){usable=false;break;}
                    if(variable_mark[x]==variable_epoch)first=std::min(first,x);
                    else if(apos[x]<0&&helper_mark[x]!=variable_epoch&&h[x]<target){usable=false;break;}
                }
                if(!usable||e!=first)continue; // 每个物理三角形一次，保留重复投影的支持数。
                current_support_adapter::Role role;Mask required(words,0);std::vector<Query> high;
                for(int x:t) {
                    if(variable_mark[x]==variable_epoch)role.positions.push_back(position[x]);
                    else if(helper_mark[x]==variable_epoch)role.required_helpers.push_back(x);
                    else if(apos[x]>=0) {
                        if(g.trussness[x]<target)required[apos[x]/64]|=std::uint64_t{1}<<(apos[x]%64);
                    } else if(g.trussness[x]<target) {
                        high.emplace_back(x,target);queries.emplace_back(x,target);
                    }
                }
                std::sort(role.positions.begin(),role.positions.end());
                std::sort(role.required_helpers.begin(),role.required_helpers.end());
                role.required_incumbents=decode(required,A);
                if(!high.empty())pending.push_back({out.models.size(),model.roles.size(),std::move(high)});
                model.roles.push_back(std::move(role));++out.roles;
            }
            out.models.push_back(std::move(model));
        }
    }
    out.raw_queries=queries.size();out.high=index(m,A,events,std::move(queries));
    for(const auto& item:pending) {
        auto& role=out.models[item.model].roles[item.role];
        Mask required(words,0);
        for(int a:role.required_incumbents)required[apos[a]/64]|=std::uint64_t{1}<<(apos[a]%64);
        for(const auto& query:item.high) {
            const auto& mask=out.high.labels.at(query).mask;
            for(std::size_t w=0;w<words;++w)required[w]|=mask[w];
        }
        role.required_incumbents=decode(required,A);
    }
    for(const auto& model:out.models)for(const auto& role:model.roles)out.required_id_entries+=role.required_incumbents.size();
#if ATR_CLEANUP_AUDIT
    // Audited real trajectories verify every round against the unchanged builder.
    const auto reference=build_legacy(g,A,h,triangles);
    require(reference.models.size()==out.models.size(),"old partition count changed");
    for(std::size_t j=0;j<out.models.size();++j)
        require(out.models[j].source==reference.models[j].source &&
                out.models[j].core_edges==reference.models[j].edges,
                "old partition membership changed");
#endif
    return out;
}

#ifndef ATR_EXCHANGE_EHMINUS
#define ATR_EXCHANGE_EHMINUS 1
#endif
inline BuildResult build(const Graph& g,const std::vector<int>& A,const std::vector<int>& h,
        const std::vector<Triangle>& triangles) {
#if ATR_EXCHANGE_EHMINUS
    return build_fixed_partition_ehminus(g,A,h,triangles);
#else
    return build_legacy(g,A,h,triangles);
#endif
}

inline std::vector<Triangle> graph_triangles(const Graph& g) {
    std::vector<Triangle> triangles;
    // 侧边表与原公共邻居同序；仍只在最小边 ID 处收录三角形。
    for(int e=0;e<g.m;++e)for(const auto& sides:g.triangle_sides[e]) {
        const int f=sides.first,d=sides.second;
        if(e<f&&e<d){Triangle t{e,f,d};std::sort(t.begin(),t.end());triangles.push_back(t);}
    }
    return triangles;
}
}}}

// root 排序只读取变量与三角形；旧 anchor 的依赖标签仍留在原模型中。
#include "common/root/RootedCanonicalCertificate.h"
namespace atr { namespace certificate_portfolio { namespace current_root_view {
inline canonical_detail::CertificateModel make(const current_support_adapter::Model& model) {
    canonical_detail::CertificateModel out;
    out.component_id=model.component_id;out.source_k=model.source;out.target_k=model.source+1;
    out.core_edges=model.edges;out.incident_triangles.resize(model.edges.size());
    // Root grouping, distances and peeling see only the original EH support.
    for(const auto& role:model.roles){if(!role.required_helpers.empty())continue;const int id=out.triangles.size();
        out.triangles.push_back({role.positions});
        for(int p:role.positions)out.incident_triangles.at(p).push_back(id);
    }
    return out;
}
}}}
