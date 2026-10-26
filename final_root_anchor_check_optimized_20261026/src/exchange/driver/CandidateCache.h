#pragma once

// 候选构造与跨轮缓存：root 后缀构建 → 工作量统计 → 依赖核验 → 复用或重建。
// 只有模型、anchor 映射和收益标签均满足原复用条件，旧模板才进入本轮队列。

#include "exchange/candidates/PrefixOrder.h"
#include "exchange/retention/RetentionCandidates.h"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <cstdlib>
#include <memory>
#include <optional>
#include <type_traits>

namespace atr { namespace certificate_portfolio { namespace raw_construction_transfer {
namespace old=current_raw_retention;
using namespace current_raw_retention;
inline bool omit_history=false,budget_tail=false;
// 实际访问与跳过数进入守恒检查，不能替换为逻辑后缀数。
struct Work {
    std::size_t visits=0,skipped=0,full_suffixes=0;
};
inline Work work;
inline void (*observer)(std::size_t,std::size_t,std::size_t,const Statistics&)=nullptr;
// 保留原 observer 回调时机；当前进度由统一 Progress 负责输出。
inline void progress(std::size_t j,std::size_t n,std::size_t size,const Statistics& stats) {
    if(observer)observer(j,n,size,stats);
}
// 只终止当前 root 的后缀扫描，其余 root 和模型继续执行。
struct BudgetTailEnd {};
// 顺序流式构建，不合并候选；serial 沿用每次插入前的 raw 计数。
inline std::vector<Item> construct(const Graph& g,const std::vector<int>& A,
        const std::vector<int>& h,const std::vector<ca::Model>& models,
        const Labels& labels,Statistics& stats) {
    stats=Statistics{};work=Work{};std::vector<Item> output;
    raw_prefix_order::budget=A.size();raw_prefix_order::work={};raw_prefix_order::sparse_work={};ca::sparse_scan_work={};
    ca::require(!raw_prefix_order::enabled||(budget_tail&&omit_history),"prefix needs exact tail stop");
    old::stream_frontier_orders=omit_history;
    progress(0,models.size(),0,stats);
    for(std::size_t j=0;j<models.size();++j) {
        const auto& model=models[j];if constexpr (atr::diagnostics_enabled) ++stats.models;
        ca::require(!model.extended,"helper replacement requires the compact production constructor");
        std::vector<int> degree;
        if(budget_tail){degree.assign(model.edges.size(),0);
            for(const auto& r:model.roles)for(int p:r.positions)++degree.at(p);}
        const ca::Prepared prepared(g,A,h,model);
        raw_prefix_order::enumerate(current_root_view::make(model),
          [&](const auto& roots,const auto& order) {
            if constexpr (atr::diagnostics_enabled) ++stats.orders;
            if constexpr (atr::diagnostics_enabled) work.full_suffixes+=model.edges.size();auto remaining=labels.weights;
            long long active_credit=0;std::size_t permanent=0;
            try {
                const auto observe=[&](const auto& o) {
                    if(!o.active_count)return;
                    ca::require(!raw_prefix_order::enabled||o.active_count<=raw_prefix_order::tail_size,
                                "prefix padding was visited");
                    if constexpr (atr::diagnostics_enabled) { ++stats.suffixes;++work.visits; }
                    const int p=order.at(order.size()-o.active_count),e=model.edges.at(p);
                    if(diagnostics_enabled&&(work.visits&65535)==0)progress(j,models.size(),model.edges.size(),stats);
                    if(budget_tail) {
                        permanent+=degree.at(p)<model.source-1;
                        // 单调预算下界超限才停止，并确认当前状态确实不可行。
                        if(permanent+o.helper_count+o.required_count>A.size()) {
                            ca::require(!o.budget_feasible(),"tail bound removed feasible state");
                            if constexpr (atr::diagnostics_enabled) work.skipped+=model.edges.size()-o.active_count;
                            throw BudgetTailEnd{};
                        }
                    }
                    active_credit+=static_cast<long long>(h[e])-g.trussness[e];
                    const auto debit=[&](int edge) {
                        for(auto part:labels.by_edge.at(edge)) {
                            remaining.at(part.first)-=part.second;
                            ca::require(remaining[part.first]>=0,"repeated old unit");
                        }
                    };
                    debit(e);
                    for(int helper:o.new_helpers) {
                        active_credit+=static_cast<long long>(h[helper])-g.trussness[helper];
                        debit(helper);
                    }
                    if(!o.budget_feasible())return;
                    const long long B=o.follower_uplift+active_credit-o.addition_credit;
                    const auto upper=B+std::accumulate(remaining.begin(),remaining.end(),0LL);
                    ca::require(upper==labels.units+o.follower_uplift-o.addition_credit,
                                "raw upper unit cancellation");
                    output.push_back(Item{Key{int(o.incoming.size()),o.required_mask,remaining},B,upper,j,stats.raw,
                                          ap::Entry{B,roots.front(),o.active_count}});
                    ++stats.raw;
                };
                if(raw_prefix_order::sparse_scan)prepared.scan_sparse_counts(order,observe);
                else prepared.scan_counts(order,observe);
            } catch(const BudgetTailEnd&) {}
           },model.extended);
        progress(j+1,models.size(),model.edges.size(),stats);
    }
    if constexpr (atr::diagnostics_enabled) ca::require(work.visits+work.skipped==work.full_suffixes,"physical scan accounting");
    progress(models.size(),models.size(),0,stats);
    stats.representatives=output.size();return output;
}
}}}

// 前缀、稀疏域和扫描的物理工作量；配置显式提供，守恒检查避免漏计或混用旧轮统计。

namespace atr { namespace certificate_portfolio { namespace sparse_consumer_work {
namespace po=raw_prefix_order;
namespace ca=current_support_adapter;
struct Totals {
    po::Work prefix;
    po::SparseWork domain;
    ca::SparseScanWork scan;
};
inline Totals totals;
inline bool flag(const char* key) {
    const char*s=std::getenv(key);
    ca::require(s&&(s[0]=='0'||s[0]=='1')&&s[1]=='\0',"explicit sparse consumer flag");
    return s[0]=='1';
}
// 域压缩和扫描模式必须显式指定，保留各配置对应的原路径。
inline void configure() {
    po::sparse_domain=flag("ATR_SPARSE_DOMAIN");po::sparse_scan=flag("ATR_SPARSE_SCAN");
}
inline void reset(){totals={};}
// 只累计刚完成的实际构建，缓存命中不虚增物理工作量。
inline void accumulate() {
    if constexpr (!diagnostics_enabled) return;
    auto&p=totals.prefix;const auto&q=po::work;
    p.calls+=q.calls;p.roots+=q.roots;p.first_original+=q.first_original;
    p.incomplete_models+=q.incomplete_models;p.batched_roots+=q.batched_roots;
    p.removed+=q.removed;p.heap_positions+=q.heap_positions;p.full_positions+=q.full_positions;
    auto&d=totals.domain;const auto&e=po::sparse_work;
    d.queries+=e.queries;d.full+=e.full;d.potential+=e.potential;d.retained+=e.retained;
    d.adjacency+=e.adjacency;d.arcs+=e.arcs;d.roles+=e.roles;d.peel+=e.peel;d.tail+=e.tail;
    d.index_ticks+=e.index_ticks;d.query_ticks+=e.query_ticks;
    auto&s=totals.scan;const auto&t=ca::sparse_scan_work;
    s.calls+=t.calls;s.index_vertices+=t.index_vertices;s.index_roles+=t.index_roles;
    s.validated+=t.validated;s.initialization_incidence_visits+=t.initialization_incidence_visits;
    s.initialized_roles+=t.initialized_roles;
}
struct Writer {
    std::ofstream out;
    Writer(){if constexpr (!diagnostics_enabled) return;
        if(const char*p=std::getenv("ATR_SPARSE_CONSUMER_WORK")){
        ca::require(!std::ifstream(p).good(),"consumer sidecar exists");out.open(p);
        ca::require(bool(out),"consumer sidecar open");}}
    // 守恒式同时核对前缀总量与运行期计数，防止漏掉剪枝部分。
    template<class Physical> void record(std::size_t round,const Physical&v) {
        if(!out.is_open())return;
        const auto&p=totals.prefix;const auto&d=totals.domain;const auto&s=totals.scan;
        ca::require(p.heap_positions+p.removed==p.full_positions,"prefix sidecar conservation");
        ca::require(p.heap_positions==v.heap_positions&&p.removed==v.excluded_prefix_positions,"prefix aggregation");
        out<<std::setprecision(17)<<"{\"round\":"<<round<<",\"D\":"<<po::sparse_domain<<",\"S\":"<<po::sparse_scan
          <<",\"calls\":"<<v.calls<<",\"models\":"<<v.models<<",\"orders\":"<<v.orders
          <<",\"visited\":"<<v.visited<<",\"pruned\":"<<v.pruned<<",\"reference_suffixes\":"<<v.reference_suffixes
          <<",\"heap_positions\":"<<v.heap_positions<<",\"excluded_prefix_positions\":"<<v.excluded_prefix_positions
          <<",\"items\":"<<v.items<<",\"roots\":"<<p.roots<<",\"first_original\":"<<p.first_original
          <<",\"incomplete_models\":"<<p.incomplete_models<<",\"batched_roots\":"<<p.batched_roots
          <<",\"domain_queries\":"<<d.queries<<",\"domain_full\":"<<d.full<<",\"potential\":"<<d.potential
          <<",\"retained\":"<<d.retained<<",\"adjacency_visits\":"<<d.adjacency<<",\"arc_visits\":"<<d.arcs
          <<",\"role_visits\":"<<d.roles<<",\"peel_visits\":"<<d.peel<<",\"tail_visits\":"<<d.tail
          <<",\"domain_index_cpu\":"<<double(d.index_ticks)/CLOCKS_PER_SEC
          <<",\"domain_query_cpu\":"<<double(d.query_ticks)/CLOCKS_PER_SEC
          <<",\"scan_calls\":"<<s.calls<<",\"scan_index_vertices\":"<<s.index_vertices
          <<",\"scan_index_roles\":"<<s.index_roles<<",\"scan_validated\":"<<s.validated
          <<",\"scan_initialization_incidence_visits\":"<<s.initialization_incidence_visits
          <<",\"scan_initialized_roles\":"<<s.initialized_roles<<"}\n";
        out.flush();ca::require(bool(out),"consumer sidecar write");
    }
};
template<class Physical> void record(std::size_t round,const Physical&v){static Writer w;w.record(round,v);}
}}}

// 构建调度与计数：当前入口固定使用前缀/尾部剪枝，区分逻辑后缀数和实际访问数。

namespace atr { namespace certificate_portfolio { namespace construction_runtime {
namespace original=current_raw_retention;
namespace ct=raw_construction_transfer;
namespace po=raw_prefix_order;
using namespace current_raw_retention;
// 环境仍解析原有值；本入口只允许 mode==2，其他值先报错。
inline int mode=0; 
// 实际工作量与 logical 分离；后者含缓存节省和被剪枝的参考后缀。
struct Physical {
    std::size_t calls=0,models=0,orders=0,visited=0,pruned=0,reference_suffixes=0;
    std::size_t heap_positions=0,excluded_prefix_positions=0,items=0;
};
inline Physical physical;
inline std::size_t current_model_size=0;
inline void reset() {physical={};current_model_size=0;sparse_consumer_work::reset();}
inline void observe(std::size_t j,std::size_t total,std::size_t size,const Statistics& st) {
    current_model_size=size;
    if(original::construction_progress)original::construction_progress(j,total,st);
}
// 保持同一前缀构建路径，访问数加跳过数必须覆盖完整参考域。
inline std::vector<Item> construct(const Graph& g,const std::vector<int>& A,
    const std::vector<int>& h,const std::vector<ca::Model>& models,
    const Labels& labels,Statistics& logical) {
    ca::require(mode==2,"sparse consumer requires original prefix mode");
    current_model_size=models.size()==1?models.front().edges.size():0;
    ct::omit_history=ct::budget_tail=true;po::enabled=true;
    ct::observer=diagnostics_enabled?observe:nullptr;
    auto result=ct::construct(g,A,h,models,labels,logical);
    sparse_consumer_work::accumulate();
    if constexpr (atr::diagnostics_enabled) { physical.visited+=ct::work.visits;physical.pruned+=ct::work.skipped; }
    if constexpr (atr::diagnostics_enabled) physical.reference_suffixes+=ct::work.full_suffixes;
    if constexpr (atr::diagnostics_enabled) physical.heap_positions+=po::work.heap_positions;
    if constexpr (atr::diagnostics_enabled) physical.excluded_prefix_positions+=po::work.removed;
    logical.suffixes=ct::work.full_suffixes;
    if constexpr (atr::diagnostics_enabled) { ++physical.calls;physical.models+=models.size();physical.orders+=logical.orders; }
    if constexpr (atr::diagnostics_enabled) physical.items+=result.size();
    if constexpr (atr::diagnostics_enabled) ca::require(physical.visited+physical.pruned==physical.reference_suffixes,"physical scan conservation");
    if constexpr (atr::diagnostics_enabled) ca::require(physical.heap_positions+physical.excluded_prefix_positions==physical.reference_suffixes,"heap conservation");
    return result;
}
// 缓存节省量加本轮实际构建量必须等于逻辑域。
inline void check(const Statistics& logical,std::size_t cached_orders,std::size_t cached_suffixes) {
    if constexpr (!diagnostics_enabled) return;
    ca::require(logical.orders==physical.orders+cached_orders,"round order conservation");
    ca::require(logical.suffixes==physical.visited+physical.pruned+cached_suffixes,"round suffix conservation");
}
// 唯一调用点已经无条件执行 check；这里只输出同一份统计。
inline void summary(std::ostream& out,std::size_t round,const Statistics& logical,
                    std::size_t cached_orders,std::size_t cached_suffixes) {
    out<<"{\"event\":\"construction_work\",\"round\":"<<round<<",\"mode\":"<<mode
       <<",\"logical_orders\":"<<logical.orders<<",\"logical_suffixes\":"<<logical.suffixes
       <<",\"actual_orders\":"<<physical.orders<<",\"visited\":"<<physical.visited
       <<",\"pruned\":"<<physical.pruned<<",\"cached_orders\":"<<cached_orders
       <<",\"cached_suffixes\":"<<cached_suffixes<<",\"heap_positions\":"<<physical.heap_positions
       <<",\"excluded_prefix_positions\":"<<physical.excluded_prefix_positions<<",\"rebuilt_items\":"<<physical.items<<"}\n";
    out.flush();ca::require(bool(out),"construction work output");
}
}}}

// 跨轮复用候选模板：模板保存局部扣减，当前全局权重参与重建，不能沿用旧轮评分。

#include <functional>

namespace atr { namespace certificate_portfolio { namespace current_candidate_reuse {
namespace rr=construction_runtime;
namespace ca=current_support_adapter;
namespace cn=current_support_native;
struct Work {
    std::size_t clean=0,dirty=0,reused_items=0,rebuilt_items=0;
    std::size_t saved_orders=0,saved_suffixes=0;
};
// q 是新增数；required 表示必保留旧锚边 D；excluded 用当前权重重建该候选 w。
struct Template {
    int q;rr::Mask required;long long B;current_absolute_profile::Entry locator;
    std::vector<std::pair<int,long long>> excluded;
};
struct Entry {std::vector<Template> items;rr::Statistics logical;std::vector<int> helper_dependencies;};

// component_id 仅供本轮定位；依赖 source、边顺序和角色内容判断复用。
inline bool same_model(const ca::Model& a,const ca::Model& b) {
    if(a.core_edges!=b.core_edges||a.source!=b.source||a.core_seed!=b.core_seed||a.extended!=b.extended||a.edges!=b.edges||a.helpers!=b.helpers||a.roles.size()!=b.roles.size())return false;
    for(std::size_t i=0;i<a.roles.size();++i)
        if(a.roles[i].positions!=b.roles[i].positions||
           a.roles[i].required_incumbents!=b.roles[i].required_incumbents||
           a.roles[i].required_helpers!=b.roles[i].required_helpers)return false;
    return true; 
}

// 将上一轮的锚边/标签编号映射到本轮；按实际边集合比较标签，不依赖旧编号。
struct Remapping {
    std::vector<std::vector<int>> names;
    std::vector<int> label_map, anchor_map;
    std::size_t words;
    Remapping(const std::vector<int>& A, const rr::Labels& labels,
              const std::vector<int>& old_anchors, const std::vector<std::vector<int>>& old_labels)
        : label_map(old_labels.size(),-1), anchor_map(old_anchors.size(),-1), words((A.size()+63)/64) {
        std::map<std::vector<int>,int> ids;
        for(const auto& mask:labels.masks){auto v=cn::decode(mask,A);
            ids.emplace(v,names.size());names.push_back(std::move(v));}
        ids.emplace(std::vector<int>{},names.size());names.emplace_back();
        ca::require(labels.weights.size()==names.size(),"cache label dimensions");
        for(std::size_t i=0;i<old_labels.size();++i){auto p=ids.find(old_labels[i]);
            if(p!=ids.end())label_map[i]=p->second;}
        for(std::size_t i=0;i<old_anchors.size();++i){auto p=std::lower_bound(A.begin(),A.end(),old_anchors[i]);
            if(p!=A.end()&&*p==old_anchors[i])anchor_map[i]=p-A.begin();}
    }
    rr::Mask mask(const rr::Mask& old) const {
        rr::Mask result(words,0);
        for(std::size_t w=0;w<old.size();++w){auto bits=old[w];while(bits){
            const int j=anchor_map.at(w*64+__builtin_ctzll(bits));
            ca::require(j>=0,"clean template lost required anchor");
            result[j/64]|=std::uint64_t{1}<<(j%64);bits&=bits-1;}}
        return result;
    }
    bool same_edge_labels(const ca::Model& model,
            const std::vector<std::vector<std::pair<int,long long>>>& old,
            const rr::Labels& labels,const std::vector<int>* used_helpers=nullptr) const {
        // 排序后立即比较，缓冲不逃出本函数，可沿模型的边顺序复用。
        std::vector<std::pair<int,long long>> mapped;
        for(const auto* domain:{&model.edges,used_helpers?used_helpers:&model.helpers})for(int e:*domain){mapped.clear();
            for(auto part:old.at(e)){const int id=label_map.at(part.first);
                if(id<0)return false;
                mapped.emplace_back(id,part.second);}
            std::sort(mapped.begin(),mapped.end());
            if(mapped!=labels.by_edge.at(e))return false;}
        return true;
    }
};

// 非稀疏键配置也遵守同一依赖核验，保留显式配置下的原行为。
class Cache {
    bool ready_=false;
    std::vector<int> anchors_,baseline_;
    std::map<std::tuple<int,int,bool>,std::size_t> owner_;
    std::vector<ca::Model> models_;
    std::vector<std::vector<int>> label_ids_;
    std::vector<std::vector<std::pair<int,long long>>> edge_labels_;
    std::vector<Entry> entries_;
public:
    
    std::vector<rr::Item> construct(const Graph& g,const std::vector<int>& A,
          const std::vector<int>& h,const std::vector<ca::Model>& models,
          const rr::Labels& labels,rr::Statistics& logical,Work& work,
          std::function<void(std::size_t,std::size_t,const Work&)> progress={}) {
        if constexpr (atr::diagnostics_enabled) ca::require(!ready_||baseline_==g.trussness,"cache graph baseline changed");
        Remapping remap(A,labels,anchors_,label_ids_);
        std::vector<Entry> next(models.size());std::map<std::tuple<int,int,bool>,std::size_t> owner;
        std::vector<rr::Item> result;logical=rr::Statistics{};work=Work{};
        for(std::size_t j=0;j<models.size();++j){const auto& model=models[j];
            ca::require(!model.edges.empty(),"empty model");
            const auto identity=std::make_tuple(model.source,model.core_seed<0?model.edges.front():model.core_seed,model.extended);
            ca::require(owner.emplace(identity,j).second,"duplicate cache model identity");
            if(progress)progress(j,models.size(),work);
            int old=-1;if(ready_&&anchors_.size()==A.size()){const auto it=owner_.find(identity);if(it!=owner_.end())old=it->second;}
            // 模型和每条边的标签依赖同时不变才复用；候选得分仍按本轮权重构造。
            const bool clean=old>=0&&same_model(models_.at(old),model)&&remap.same_edge_labels(model,edge_labels_,labels);
            auto& entry=next[j];
            if(clean){if constexpr (atr::diagnostics_enabled) ++work.clean;entry=std::move(entries_.at(old));
                if constexpr (atr::diagnostics_enabled) { work.reused_items+=entry.items.size();work.saved_orders+=entry.logical.orders; }
                if constexpr (atr::diagnostics_enabled) work.saved_suffixes+=entry.logical.suffixes;
                for(auto& item:entry.items){item.required=remap.mask(item.required);
                    for(auto& d:item.excluded){d.first=remap.label_map.at(d.first);
                        ca::require(d.first>=0,"clean template lost local unit label");}}
            }else{if constexpr (atr::diagnostics_enabled) ++work.dirty;
                
                auto raw=rr::construct(g,A,h,std::vector<ca::Model>{model},labels,entry.logical);
                if constexpr (atr::diagnostics_enabled) work.rebuilt_items+=raw.size();entry.items.reserve(raw.size());
                for(const auto& item:raw){Template t{item.key.q,item.key.required,item.B,item.locator,{}};
                    for(std::size_t l=0;l<labels.weights.size();++l){const auto d=labels.weights[l]-item.key.weights[l];
                        ca::require(d>=0,"negative local debit");if(d)t.excluded.emplace_back(l,d);}
                    entry.items.push_back(std::move(t));}
            }
            if constexpr (atr::diagnostics_enabled) ++logical.models;logical.orders+=entry.logical.orders;logical.suffixes+=entry.logical.suffixes;
            for(const auto& t:entry.items){auto weights=labels.weights;
                for(auto d:t.excluded){weights.at(d.first)-=d.second;ca::require(weights[d.first]>=0,"negative rebased weight");}
                const auto upper=t.B+std::accumulate(weights.begin(),weights.end(),0LL);
                result.push_back(rr::Item{rr::Key{t.q,t.required,std::move(weights)},t.B,upper,j,result.size(),t.locator});}
        }
        logical.raw=result.size();logical.representatives=result.size();
        
        // 保存完整依赖快照供下一轮核验，不作 Top-K 淘汰。
        anchors_=A;models_=models;edge_labels_=labels.by_edge;
        if constexpr (atr::diagnostics_enabled) baseline_=g.trussness;
        label_ids_=std::move(remap.names);entries_=std::move(next);owner_=std::move(owner);ready_=true;
        if(progress)progress(models.size(),models.size(),work);
        return result;
    }
};

}}}

// 稀疏候选缓存：只复用结构和局部标签均未变化的模型，每轮重映射锚边与标签编号。

namespace atr { namespace certificate_portfolio { namespace sparse_key_cache {
namespace rr=current_raw_retention;
namespace cr=current_candidate_reuse;
namespace rt=construction_runtime;
namespace ct=raw_construction_transfer;
namespace po=raw_prefix_order;
namespace ca=current_support_adapter;
namespace cn=current_support_native;
namespace sk=sparse_keys;
using Template=cr::Template;
using Entry=cr::Entry;
using Work=cr::Work;

// 重建单模型模板：excluded 记录该后缀扣掉的旧标签单元。
// 调用者持有模型直到本次构建结束；只读引用省去单元素 vector 带来的深复制。
inline std::vector<Template> cold(const Graph& g,const std::vector<int>& A,
    const std::vector<int>& h,const ca::Model& m,
    const rr::Labels& labels,rr::Statistics& logical,std::vector<int>* used_helpers=nullptr){
    ca::require(rt::mode==2,"sparse keys require frozen prefix baseline");
    rt::current_model_size=m.edges.size();
    ct::omit_history=ct::budget_tail=true;po::enabled=true;
    ct::observer=diagnostics_enabled?rt::observe:nullptr;
    logical={};ct::work={};po::budget=A.size();po::work={};po::sparse_work={};ca::sparse_scan_work={};rr::stream_frontier_orders=true;
    std::vector<Template> output;ct::progress(0,1,0,logical);
    if constexpr (atr::diagnostics_enabled) ++logical.models;
    std::optional<ca::Model> original;
    if(m.extended)original.emplace(ca::original_support(m));
    const auto& base=original?*original:m;
    std::unique_ptr<anchor_replacement::Index> replacement;
    std::unique_ptr<anchor_replacement::Index::Cursor> checker;
    if(m.extended) {
        replacement=std::make_unique<anchor_replacement::Index>(ca::replacement_index(m));
        checker=std::make_unique<anchor_replacement::Index::Cursor>(*replacement);
    }
    std::vector<int> degree(m.edges.size(),0);
    for(const auto& role:base.roles)for(int p:role.positions)++degree.at(p);
    const ca::Prepared prepared(g,A,h,base);
    // Reuse only helper-label scratch; every emitted Debit still owns its values.
    std::vector<long long> helper_debit(checker?labels.weights.size():0,0);
    std::vector<int> helper_labels;
    po::enumerate(current_root_view::make(base),[&](const auto& roots,const auto& order){
        if constexpr (atr::diagnostics_enabled) ++logical.orders;
        if constexpr (atr::diagnostics_enabled) ct::work.full_suffixes+=m.edges.size();
        std::map<int,long long> excluded;
        long long active_credit=0,debit_sum=0;std::size_t permanent=0;
        if(checker)checker->reset(order);
        // Along one suffix scan D only grows. Decode it again only when it changes.
        std::vector<int> helper_required;
        try{const auto observe=[&](const auto& o){
            if(!o.active_count)return;
            ca::require(o.active_count<=po::tail_size,"prefix padding visited");
            if constexpr (atr::diagnostics_enabled) { ++logical.suffixes;++ct::work.visits; }
            const int p=order.at(order.size()-o.active_count),e=m.edges.at(p);
            if(checker)checker->set_active(p,true);
            if(diagnostics_enabled&&(ct::work.visits&65535)==0)ct::progress(0,1,m.edges.size(),logical);
            permanent+=degree.at(p)<m.source-1;
            // Replacement is a postprocessing step on the original budget-
            // feasible suffix family. Preserve its existing safe pruning.
            if(permanent+o.required_count>A.size()){
                ca::require(!o.budget_feasible(),"tail bound removed feasible state");
                if constexpr (atr::diagnostics_enabled) ct::work.skipped+=m.edges.size()-o.active_count;
                throw ct::BudgetTailEnd{};
            }
            active_credit+=static_cast<long long>(h[e])-g.trussness[e];
            for(auto part:labels.by_edge.at(e)){
                auto& count=excluded[part.first];count+=part.second;debit_sum+=part.second;
                ca::require(part.second>0&&count<=labels.weights.at(part.first),"invalid local debit");
            }
            const long long B=o.follower_uplift+active_credit-o.addition_credit;
            if(o.budget_feasible()) {
                const auto upper=labels.units+o.follower_uplift-o.addition_credit;
                ca::require(upper==B+labels.units-debit_sum,"sparse raw upper cancellation");
                output.push_back(Template{int(o.incoming.size()),o.required_mask,B,
                    current_absolute_profile::Entry{B,roots.front(),o.active_count,false},
                    sk::Debit(excluded.begin(),excluded.end())});++logical.raw;
            }
            // Do not charge helpers to existing followers. The replacement
            // examines only deficient core anchors after the original scan.
            if constexpr(std::decay_t<decltype(o)>::incoming_positions) {
            if(!checker||o.incoming.size()<2||o.incoming.size()+o.required_count>A.size())return;
            if(helper_required.size()!=o.required_count)helper_required=o.required();
            if constexpr(atr::diagnostics_enabled)
                ca::require(helper_required==o.required(),"helper required-input reuse differs");
            const auto choice=checker->choose_positions(o.incoming,helper_required,
                [&](int pos){return o.support[pos];});
            if(!choice.improved())return;
            const auto q=o.incoming.size()-choice.promoted.size()+choice.helpers.size();
            ca::require(q<o.incoming.size(),"replacement failed to reduce incoming anchors");
            if(q+choice.required.size()>A.size())return;
            long long replacement_B=B;
            for(int edge:choice.promoted)replacement_B+=m.source+1-g.trussness[edge];
            helper_labels.clear();
            for(int helper:choice.helpers)for(auto part:labels.by_edge.at(helper)) {
                if constexpr(atr::diagnostics_enabled)ca::require(part.second>0,"nonpositive helper debit");
                auto& count=helper_debit.at(part.first);
                if(count==0)helper_labels.push_back(part.first);
                count+=part.second;
            }
            // Merge the helper delta directly into the final sorted vector,
            // avoiding a full temporary map copy for every auxiliary variant.
            std::sort(helper_labels.begin(),helper_labels.end());
            sk::Debit replacement_excluded;
            replacement_excluded.reserve(excluded.size()+helper_labels.size());
            auto old_debit=excluded.begin();
            for(int label:helper_labels) {
                while(old_debit!=excluded.end()&&old_debit->first<label)
                    replacement_excluded.push_back(*old_debit++);
                auto count=helper_debit[label];helper_debit[label]=0;
                if(old_debit!=excluded.end()&&old_debit->first==label) {
                    count+=old_debit->second;++old_debit;
                }
                replacement_excluded.emplace_back(label,count);
            }
            replacement_excluded.insert(replacement_excluded.end(),old_debit,excluded.end());
            if constexpr(atr::diagnostics_enabled) {
                auto expected=excluded;
                for(int helper:choice.helpers)for(auto part:labels.by_edge.at(helper))
                    expected[part.first]+=part.second;
                ca::require(replacement_excluded==sk::Debit(expected.begin(),expected.end()),"helper debit merge differs");
            }
            rr::Mask required;
            if(choice.required==helper_required)required=o.required_mask;
            else {
                required.assign((A.size()+63)/64,0);
                for(int anchor:choice.required){
                    const auto it=std::lower_bound(A.begin(),A.end(),anchor);
                    ca::require(it!=A.end()&&*it==anchor,"replacement required old anchor");
                    const auto j=it-A.begin();required[j/64]|=std::uint64_t{1}<<(j%64);
                }
            }
            output.push_back(Template{int(q),std::move(required),replacement_B,
                current_absolute_profile::Entry{replacement_B,roots.front(),o.active_count,true},
                std::move(replacement_excluded)});++logical.raw;
            if(used_helpers)used_helpers->insert(used_helpers->end(),choice.helpers.begin(),choice.helpers.end());
            }
        };
        if(checker) {
            if(po::sparse_scan)prepared.scan_sparse_helper_positions(order,observe);
            else prepared.scan_helper_positions(order,observe);
        } else {
            if(po::sparse_scan)prepared.scan_sparse_counts(order,observe);
            else prepared.scan_counts(order,observe);
        }
        }catch(const ct::BudgetTailEnd&){}
    });
    ct::progress(1,1,m.edges.size(),logical);
    logical.representatives=output.size();
    if constexpr (atr::diagnostics_enabled) ca::require(ct::work.visits+ct::work.skipped==ct::work.full_suffixes,"sparse physical scan accounting");
    ct::progress(1,1,0,logical);
    if constexpr (atr::diagnostics_enabled) { rt::physical.visited+=ct::work.visits;rt::physical.pruned+=ct::work.skipped; }
    if constexpr (atr::diagnostics_enabled) rt::physical.reference_suffixes+=ct::work.full_suffixes;
    if constexpr (atr::diagnostics_enabled) { rt::physical.heap_positions+=po::work.heap_positions;rt::physical.excluded_prefix_positions+=po::work.removed; }
    logical.suffixes=ct::work.full_suffixes;
    if constexpr (atr::diagnostics_enabled) { ++rt::physical.calls;rt::physical.models+=1;rt::physical.orders+=logical.orders; }
    if constexpr (atr::diagnostics_enabled) rt::physical.items+=output.size();
    if constexpr (atr::diagnostics_enabled) ca::require(rt::physical.visited+rt::physical.pruned==rt::physical.reference_suffixes,"sparse runtime scan conservation");
    if constexpr (atr::diagnostics_enabled) ca::require(rt::physical.heap_positions+rt::physical.excluded_prefix_positions==rt::physical.reference_suffixes,"sparse runtime heap conservation");
    sparse_consumer_work::accumulate();
    if(used_helpers) {
        std::sort(used_helpers->begin(),used_helpers->end());
        used_helpers->erase(std::unique(used_helpers->begin(),used_helpers->end()),used_helpers->end());
    }
    return output;
}

// 只保留前后两代缓存；不按得分截断或丢弃模板。
class Cache {
    bool enabled_,ready_=false;
    cr::Cache dense_cache_;
    std::vector<int> anchors_,baseline_;
    std::map<std::tuple<int,int,bool>,std::size_t> owner_;
    std::vector<ca::Model> models_;
    std::vector<std::vector<int>> label_ids_;
    std::vector<std::vector<std::pair<int,long long>>> edge_labels_;
    std::vector<Entry> entries_;
public:
    explicit Cache(bool enabled=true):enabled_(enabled){}
    sk::Batch construct(const Graph& g,const std::vector<int>& A,const std::vector<int>& h,
        const std::vector<ca::Model>& models,const rr::Labels& labels,rr::Statistics& logical,Work& work,
        std::function<void(std::size_t,std::size_t,const Work&)> progress={}){
        sk::Batch batch;batch.compact=enabled_;
        if(!enabled_){batch.dense=dense_cache_.construct(g,A,h,models,labels,logical,work,progress);return batch;}
        if constexpr (atr::diagnostics_enabled) ca::require(!ready_||baseline_==g.trussness,"cache graph baseline changed");
        cr::Remapping remap(A,labels,anchors_,label_ids_);
        std::vector<Entry> next(models.size());std::map<std::tuple<int,int,bool>,std::size_t> owner;
        sk::Interner interner(labels);logical={};work={};
        for(std::size_t j=0;j<models.size();++j){const auto& model=models[j];
            ca::require(!model.edges.empty(),"empty model");
            const auto identity=std::make_tuple(model.source,model.core_seed<0?model.edges.front():model.core_seed,model.extended);
            ca::require(owner.emplace(identity,j).second,"duplicate cache model identity");
            if(progress)progress(j,models.size(),work);
            int old=-1;if(ready_&&anchors_.size()==A.size()){const auto it=owner_.find(identity);if(it!=owner_.end())old=it->second;}
            // 复用要求同模型结构、同局部标签，不能只比较当前 component_id。
            const bool clean=old>=0&&cr::same_model(models_.at(old),model)&&remap.same_edge_labels(model,edge_labels_,labels,&entries_.at(old).helper_dependencies);
            auto& entry=next[j];
            if(clean){if constexpr (atr::diagnostics_enabled) ++work.clean;entry=std::move(entries_.at(old));
                if constexpr (atr::diagnostics_enabled) { work.reused_items+=entry.items.size();work.saved_orders+=entry.logical.orders;work.saved_suffixes+=entry.logical.suffixes; }
                for(auto& item:entry.items){item.required=remap.mask(item.required);
                    for(auto& d:item.excluded){d.first=remap.label_map.at(d.first);ca::require(d.first>=0,"clean template lost local unit label");}
                    std::sort(item.excluded.begin(),item.excluded.end());}
            }else{if constexpr (atr::diagnostics_enabled) ++work.dirty;
                entry.items=cold(g,A,h,model,labels,entry.logical,&entry.helper_dependencies);
                if constexpr (atr::diagnostics_enabled) work.rebuilt_items+=entry.items.size();}
            if constexpr (atr::diagnostics_enabled) ++logical.models;logical.orders+=entry.logical.orders;logical.suffixes+=entry.logical.suffixes;
            for(const auto& t:entry.items){auto key=interner.get(t.q,t.required,t.excluded);
                batch.sparse.push_back(sk::Item{key,t.B,t.B+key->sum(),j,batch.sparse.size(),t.locator});}
        }
        logical.raw=batch.sparse.size();logical.representatives=batch.sparse.size();batch.key_work=interner.work();
        // 全部模板重映射后整体替换旧状态，避免前后两轮编号混用。
        anchors_=A;models_=models;edge_labels_=labels.by_edge;
        if constexpr (atr::diagnostics_enabled) baseline_=g.trussness;
        label_ids_=std::move(remap.names);entries_=std::move(next);owner_=std::move(owner);ready_=true;
        if(progress)progress(models.size(),models.size(),work);
        return batch;
    }
};
}}}
