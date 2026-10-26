#pragma once

// 单轮交换调度：构建当前模型和候选队列，逐个恢复方案，交给删除后端核验。
// 后端可行且 LB>0 才接受；失败后继续尝试，候选耗尽则自然停止。
// 文件前部集中定义配置、结果类型和工作量日志；日志不参与候选判断。

#include <cstdlib>
#include <fstream>
#include <iomanip>
#include "exchange/retention/RetentionQueue.h"
namespace atr { namespace certificate_portfolio { namespace budget_upper_logging {
// 显式要求 0..3 模式，防止环境默认值改变实验配置。
inline int mode(){static const int value=[](){const char*s=std::getenv("ATR_RETENTION_BOUNDS");
    current_raw_retention::ca::require(s&&s[0]>='0'&&s[0]<='3'&&s[1]=='\0',"explicit budget-bound mode");return s[0]-'0';}();return value;}
// 每个输出文件只允许新建，写后检查流状态。
struct Writer {
    std::ofstream out;
    Writer(){if constexpr (!diagnostics_enabled) return;
        if(const char*p=std::getenv("ATR_BUDGET_BOUND_WORK")){
        current_raw_retention::ca::require(!std::ifstream(p).good(),"bound sidecar exists");out.open(p);
        current_raw_retention::ca::require(bool(out),"bound sidecar open");}}
    void record(std::size_t round,const sparse_key_order::Statistics&q,double constructor_cpu){
        if(!diagnostics_enabled||!out.is_open())return;
        out<<std::setprecision(17)<<"{\"round\":"<<round<<",\"mode\":"<<mode()
          <<",\"members\":"<<q.members<<",\"groups\":"<<q.groups<<",\"solved\":"<<q.solved
          <<",\"emitted\":"<<q.emitted<<",\"nonpositive_members\":"<<q.nonpositive_members
          <<",\"branches\":"<<q.branches<<",\"transitions\":"<<q.transitions
          <<",\"refined\":"<<q.refined<<",\"bound_a\":"<<q.bound_a<<",\"bound_b\":"<<q.bound_b
          <<",\"certified_groups\":"<<q.certified_groups<<",\"bound_cpu_seconds\":"<<q.bound_cpu_seconds
          <<",\"queue_constructor_cpu_seconds\":"<<constructor_cpu<<"}\n";
        out.flush();current_raw_retention::ca::require(bool(out),"bound sidecar write");
    }
};
inline void record(std::size_t round,const sparse_key_order::Statistics&q,double constructor_cpu){
    static Writer writer;writer.record(round,q,constructor_cpu);
}
}}}

// 一轮交换只保存实际计算的状态；历史日志的恒零字段在 main 中直接写出。
#include <chrono>
#include "exchange/certificates/ReleaseEquivalenceBlockPlanner.h"
namespace atr { namespace certificate_portfolio { namespace integrated_round {
using Clock = std::chrono::steady_clock;
inline double elapsed(Clock::time_point start) {
    return std::chrono::duration<double>(atr::diagnostic_now()-start).count();
}
struct Result {
    bool accepted = false;
    PortfolioReleasePlan plan;
    std::size_t attempts=0, searches=0;
    double search_seconds=0, release_seconds=0;
};

}}}

// 连接候选构建、按 H 排序的保留集队列与真实删除后端，核验状态边界并输出轨迹。

#include <ctime>
#include "exchange/driver/CandidateCache.h"
#ifndef ATR_CLEANUP_AUDIT
#define ATR_CLEANUP_AUDIT 0
#endif
#ifndef RAW_RETENTION_SHARE
#error "Set RAW_RETENTION_SHARE and RAW_RETENTION_LAZY explicitly"
#endif
#ifndef RAW_RETENTION_LAZY
#error "Set RAW_RETENTION_SHARE and RAW_RETENTION_LAZY explicitly"
#endif
static_assert((RAW_RETENTION_SHARE==0||RAW_RETENTION_SHARE==1)&&(RAW_RETENTION_LAZY==0||RAW_RETENTION_LAZY==1));

namespace atr { namespace certificate_portfolio { namespace raw_trajectory {
namespace rr=current_raw_retention;
namespace ro=sparse_key_order;
namespace cn=current_support_native;
namespace cr=sparse_key_cache;
namespace runtime=construction_runtime;
inline bool flag(const char* key){const char* v=std::getenv(key);
    rr::ca::require(v&&(std::string(v)=="0"||std::string(v)=="1"),"explicit reuse switch required");return *v=='1';}
// 一个进程只接收一张不可变图；三角形可复用，候选还需逐模型核验依赖。
struct ReuseLifetime {
    const Graph* graph=nullptr;
    bool candidates=flag("RAW_REUSE_CANDIDATES"),triangles=flag("RAW_REUSE_TRIANGLES");
    bool compact=flag("ATR_SPARSE_KEYS");
    cr::Cache cache{compact};std::vector<cn::Triangle> static_triangles;
    ReuseLifetime(){const char* s=std::getenv("ATR_CONSTRUCTION_MODE");
        rr::ca::require(s&&(std::string(s)=="0"||std::string(s)=="1"||std::string(s)=="2"),"explicit constructor mode");
        runtime::mode=*s-'0';sparse_consumer_work::configure();rr::ca::require(!compact||(candidates&&runtime::mode==2),"compact keys require prefix/cache baseline");}
};
inline ReuseLifetime& lifetime(){static ReuseLifetime value;return value;}
// 当前使用的进度和工作量输出；写失败显式报错，避免静默丢失实验轨迹。
struct Progress {
    using Clock=std::chrono::steady_clock;
    std::ofstream out,key_out;std::string dataset,phase;
    std::size_t round=0,done=0,total=0;long long gain=-1;
    std::clock_t cpu=0;Clock::time_point wall,last=atr::diagnostic_now();
    Progress(){if constexpr (!diagnostics_enabled) return;
        if(const char* path=std::getenv("ATR_REUSE_PROGRESS")){
        rr::ca::require(!std::ifstream(path).good(),"progress output already exists");out.open(path);rr::ca::require(bool(out),"progress open");}
        if(const char* name=std::getenv("ATR_DATASET"))dataset=name;
        if(const char* path=std::getenv("ATR_KEY_WORK")){rr::ca::require(!std::ifstream(path).good(),"key work exists");
            key_out.open(path);rr::ca::require(bool(key_out),"key work open");}}
    void write(const char* event,bool force=false,std::size_t orders=0,std::size_t suffixes=0,std::size_t raw=0){
        if(!diagnostics_enabled||!out.is_open())return;
        const auto now=atr::diagnostic_now();
        if(!force&&std::chrono::duration<double>(now-last).count()<60)return;
        last=now;
        out<<std::setprecision(17)<<"{\"event\":\""<<event<<"\",\"dataset\":\""<<dataset
            <<"\",\"round\":"<<round<<",\"phase\":\""<<phase<<"\",\"done\":"<<done<<",\"total\":"<<total
            <<",\"gain\":"<<gain<<",\"orders\":"<<orders<<",\"suffixes\":"<<suffixes<<",\"items\":"<<raw
            <<",\"accepted_exchanges\":"<<round<<",\"current_model_size\":"<<runtime::current_model_size
            <<",\"completed_calls_visited\":"<<runtime::physical.visited
            <<",\"completed_calls_pruned\":"<<runtime::physical.pruned
            <<",\"cpu_seconds\":"<<double(atr::diagnostic_clock()-cpu)/CLOCKS_PER_SEC
            <<",\"wall_seconds\":"<<std::chrono::duration<double>(now-wall).count()<<"}\n";out.flush();rr::ca::require(bool(out),"progress write");}
    void begin(const char* name,std::size_t n=0){if constexpr (!diagnostics_enabled) return;phase=name;done=0;total=n;cpu=atr::diagnostic_clock();wall=atr::diagnostic_now();write("start",true);}
    void end(){write("complete",true);}
};
inline Progress& progress(){static Progress value;return value;}
inline void construct_progress(std::size_t j,std::size_t total,const rr::Statistics& st){auto&p=progress();
    if(p.phase!="reuse_candidates"){p.done=j;p.total=total;}
    p.write("progress",false,st.orders,st.suffixes,st.raw);}
template<class V>void json(const V& v){std::cout<<'[';bool first=true;for(auto x:v){if(!first)std::cout<<',';first=false;std::cout<<x;}std::cout<<']';}
// 本轮独占模型、标签与队列；标签地址被队列引用，State 留在堆上以保持地址稳定。
// A/h 指针核验调用方仍使用同一轮状态。
struct State {
    const Graph* graph;const std::vector<int>* A;const std::vector<int>* h;
    std::size_t round;
    std::vector<current_support_adapter::Model> models;
    rr::Labels labels;
    rr::Statistics population;
    std::unique_ptr<ro::Queue> queue;
    double queue_constructor_cpu=0;
    State(const Graph& g,const std::vector<int>& a,const std::vector<int>& v,std::size_t r)
        :graph(&g),A(&a),h(&v),round(r){}
};
// 将新增贡献及保留旧单元按层组成证书，总单元数必须等于队列返回的 H。
inline std::vector<CertificateAction> actions(const Graph& g,const std::vector<int>& h,
        const rr::Labels& labels,const rr::Selection& selected,const rr::Reconstruction& restored) {
    std::map<int,std::vector<int>> levels;std::set<int> U(restored.I.begin(),restored.I.end());
    U.insert(restored.action.followers.begin(),restored.action.followers.end());
    for(int e:restored.action.followers)for(int level=g.trussness[e]+1;level<=restored.action.source_trussness+1;++level)levels[level].push_back(e);
    for(const auto& unit:labels.index.labels)
        if(!U.count(unit.first.first)&&atr::retention_labels::subset(unit.second.mask,selected.kept))
            levels[unit.first.second].push_back(unit.first.first);
    std::vector<CertificateAction> out;long long total=0;
    for(auto& entry:levels) {
        std::sort(entry.second.begin(),entry.second.end());
        rr::ca::require(std::adjacent_find(entry.second.begin(),entry.second.end())==entry.second.end(),"duplicate certificate unit");
        CertificateAction action;action.component_id=entry.first;action.source_trussness=entry.first-1;
        action.boundary_anchors=restored.J;action.followers=std::move(entry.second);
        total+=action.followers.size();out.push_back(std::move(action));
    }
    rr::ca::require(total==selected.H,"trajectory certificate cardinality");
// 审计构建额外重放合并；正式后端仍执行必要的合并。
#if ATR_CLEANUP_AUDIT
    
    const auto merged=portfolio_bound_detail::merge_certified_units(out,restored.J);long long count=0;
    for(const auto& entry:merged)count+=entry.second.size();
    rr::ca::require(count==total,"trajectory merge loses units");
#endif
    return out;
}
}}}

namespace atr { namespace certificate_portfolio {
// 先构建当前模型和标签，再复用/重建候选，最后准备同一候选顺序队列。
inline std::unique_ptr<raw_trajectory::State> build_raw_retention_index(
        Graph& g,const std::vector<int>& A,const std::vector<int>& h) {
    namespace rt=raw_trajectory;
    static std::size_t round=0;auto state=std::make_unique<rt::State>(g,A,h,round++);
    auto start=atr::diagnostic_now();const auto cpu=atr::diagnostic_clock();
    auto& life=rt::lifetime();rt::rr::ca::require(!life.graph||life.graph==&g,"one immutable graph per process");life.graph=&g;
    auto& progress=rt::progress();progress.round=state->round;
    rt::rr::construction_progress=diagnostics_enabled?rt::construct_progress:nullptr;
    progress.begin("triangles");std::vector<rt::cn::Triangle> fresh_triangles;
    if(life.triangles){if(state->round==0)life.static_triangles=rt::cn::graph_triangles(g);}
    else fresh_triangles=rt::cn::graph_triangles(g);
    const auto& triangles=life.triangles?life.static_triangles:fresh_triangles;progress.end();
    progress.begin("native_models");auto native=rt::cn::build(g,A,h,triangles);progress.end();
    state->models=std::move(native.models);progress.begin("retention_labels");state->labels=rt::rr::build_labels(g,A,h,triangles);
    progress.gain=state->labels.units;progress.end();
    
    sparse_keys::Batch items;rt::cr::Work reused;
    rt::runtime::reset();
    progress.begin(life.candidates?"reuse_candidates":"cold_candidates",state->models.size());
    if(life.candidates)items=life.cache.construct(g,A,h,state->models,state->labels,state->population,reused,
        [&](std::size_t j,std::size_t n,const auto&){if constexpr (diagnostics_enabled){progress.done=j;progress.total=n;progress.write("progress");}});
    else items.dense=rt::runtime::construct(g,A,h,state->models,state->labels,state->population);
    rt::runtime::check(state->population,reused.saved_orders,reused.saved_suffixes);
    if(progress.out.is_open())rt::runtime::summary(progress.out,state->round,state->population,reused.saved_orders,reused.saved_suffixes);
    sparse_consumer_work::record(state->round,rt::runtime::physical);
    progress.done=state->models.size();progress.end();rt::rr::construction_progress=nullptr;
    progress.begin("queue_insertion",items.size());
    const auto queue_cpu=atr::diagnostic_clock();
    state->queue=std::make_unique<rt::ro::Queue>(state->labels,A.size(),RAW_RETENTION_SHARE,RAW_RETENTION_LAZY,budget_upper_logging::mode());
    state->queue_constructor_cpu=double(atr::diagnostic_clock()-queue_cpu)/CLOCKS_PER_SEC;
    items.each([&](auto item){state->queue->insert(std::move(item));if(diagnostics_enabled&&(++progress.done&65535)==0)progress.write("progress");});
    progress.end();progress.begin("queue_prepare");state->queue->prepare();progress.end();
    if(progress.key_out.is_open()){
        const auto& w=items.key_work;const auto slots=state->labels.weights.size();
        progress.key_out<<"{\"round\":"<<state->round<<",\"compact\":"<<items.compact
          <<",\"members\":"<<items.size()<<",\"groups\":"<<state->queue->statistics().groups
          <<",\"lookups\":"<<w.lookups<<",\"debit_entries\":"<<w.debit_entries
          <<",\"interned_groups\":"<<w.groups<<",\"interned_weight_slots\":"<<w.dense_weight_slots
          <<",\"legacy_dense_output_slots\":"<<(items.compact?0:items.size()*slots)
          <<",\"queue_group_weight_slots\":"<<state->queue->statistics().groups*slots<<"}\n";
        progress.key_out.flush();rt::rr::ca::require(bool(progress.key_out),"key work write");
    }
#if ATR_DIAGNOSTICS
    std::cout<<std::setprecision(17)<<"{\"event\":\"raw_build\",\"round\":"<<state->round
        <<",\"models\":"<<state->population.models<<",\"orders\":"<<state->population.orders
        <<",\"suffixes\":"<<state->population.suffixes<<",\"raw\":"<<state->population.raw
        <<",\"groups\":"<<state->queue->statistics().groups<<",\"labels\":"<<state->labels.masks.size()
        <<",\"cover\":"<<state->labels.cover.size()<<",\"F_A\":"<<state->labels.units
        <<",\"share\":"<<RAW_RETENTION_SHARE<<",\"lazy\":"<<RAW_RETENTION_LAZY
        <<",\"cpu_seconds\":"<<double(atr::diagnostic_clock()-cpu)/CLOCKS_PER_SEC
        <<",\"wall_seconds\":"<<std::chrono::duration<double>(atr::diagnostic_now()-start).count()<<"}\n";
    std::cout.flush();
#endif
    return state;
}
namespace integrated_round {
// 逐个尝试候选；拒绝后继续，返回正 LB 方案或当前候选族自然耗尽。
template<class D,class P> Result run(const Graph& g,const std::vector<int>& A,const std::vector<int>& h,
        const raw_trajectory::State& s,bool use_u1,D decision,P plan) {
    namespace rt=raw_trajectory;
    auto& progress=rt::progress();
    rt::rr::ca::require(!use_u1&&s.graph==&g&&s.A==&A&&s.h==&h,"raw round state/flags");
    Result out;
    for(;;) {
        progress.begin("queue_search");auto tick=atr::diagnostic_now();auto next=s.queue->next();++out.searches;
        progress.end();
        if(!next){out.search_seconds+=elapsed(tick);break;}
        const auto restored=rt::rr::restore(g,A,h,s.models,*next);
        auto bundle=rt::actions(g,h,s.labels,*next,restored);out.search_seconds+=elapsed(tick);
#if ATR_DIAGNOSTICS
        std::cout<<"{\"event\":\"raw_proposal\",\"round\":"<<s.round<<",\"attempt\":"<<out.attempts
            <<",\"serial\":"<<next->item.serial<<",\"model\":"<<next->item.model<<",\"H\":"<<next->H
            <<",\"B\":"<<next->item.B<<",\"I\":";rt::json(restored.I);std::cout<<",\"K\":";rt::json(restored.K);
        std::cout<<"}\n";std::cout.flush();decision(out.attempts,restored.I.size(),restored.action.followers.size(),
            next->H-s.labels.units,bundle);
#endif

        progress.begin("release_validation");tick=atr::diagnostic_now();auto planned=plan_release_equivalence_blocks(g,A,h,bundle);
        progress.end();
        out.release_seconds+=elapsed(tick);
        if constexpr (atr::diagnostics_enabled) plan(out.attempts,planned.release);
        ++out.attempts;
#if ATR_DIAGNOSTICS
        auto R=planned.release.removals;std::sort(R.begin(),R.end());std::vector<int> expected;
        std::set_difference(A.begin(),A.end(),restored.K.begin(),restored.K.end(),std::back_inserter(expected));
        // 后端必须使用恢复出的同一 I/K；可行时 R 恰为 A 中未保留的部分。
        rt::rr::ca::require(planned.release.additions==restored.I&&planned.release.required_incumbents==restored.K,
                           "raw backend I/K mismatch");
        if(planned.release.feasible)rt::rr::ca::require(R==expected,"raw backend R mismatch");
        std::cout<<"{\"event\":\"raw_plan\",\"round\":"<<s.round<<",\"attempt\":"<<out.attempts-1
            <<",\"LB\":"<<planned.release.certified_lower_bound<<",\"feasible\":"<<planned.release.feasible
            <<",\"calls\":"<<planned.stats.reverse_release_calls<<",\"prefixes\":"<<planned.stats.exact_prefixes_evaluated<<"}\n";
        std::cout.flush();
#endif

        // 接受条件是后端可行且 LB>0；主入口再验证真实 gain 增量至少为 LB。
        if(planned.release.feasible&&planned.release.certified_lower_bound>0) {
            progress.begin("accepted_plan");progress.end();
            out.accepted=true;out.plan=std::move(planned.release);break;
        }
    }
    const auto& q=s.queue->statistics();budget_upper_logging::record(s.round,q,s.queue_constructor_cpu);
    progress.begin(out.accepted?"round_return_accepted":"natural_stop");progress.end();
#if ATR_DIAGNOSTICS
    std::cout<<"{\"event\":\"raw_round\",\"round\":"<<s.round<<",\"solved\":"<<q.solved
        <<",\"groups\":"<<q.groups<<",\"emitted\":"<<q.emitted<<",\"nonpositive_members\":"<<q.nonpositive_members
        <<",\"branches\":"<<q.branches<<",\"transitions\":"<<q.transitions
        <<",\"accepted\":"<<out.accepted<<",\"exhausted\":"<<(!out.accepted)<<"}\n";std::cout.flush();
#endif
    return out;
}
}
}}
