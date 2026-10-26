
// 交换程序公共依赖；初始锚边和当前 truss 状态交给保留集队列及删除后端。
#include <chrono>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>
#include <omp.h>
#include "graph/TrussGainEvaluator.h"
using Clock=std::chrono::steady_clock;
inline double seconds(Clock::time_point t){return std::chrono::duration<double>(Clock::now()-t).count();}
inline double diagnostic_seconds(Clock::time_point t){return atr::diagnostics_enabled?seconds(t):0;}
inline void need(bool x,const char* why){if(!x)throw std::runtime_error(why);}
#include "exchange/driver/ExchangeRound.h"
namespace cp=atr::certificate_portfolio;

// 交换主入口：每轮按当前状态构建候选，后端确认后才更新；当前候选族耗尽即停止，不表示全局最优。
namespace ir=cp::integrated_round;
template<class T> void json_vector(std::ostream& out,const std::vector<T>& v) {
    out<<'[';for(size_t j=0;j<v.size();++j){if(j)out<<',';out<<v[j];}out<<']';
}
void json_action(std::ostream& out,const cp::CertificateAction& a) {
    out<<"{\"source\":"<<a.source_trussness<<",\"component\":"<<a.component_id<<",\"P\":";
    json_vector(out,a.boundary_anchors);out<<",\"F\":";json_vector(out,a.followers);out<<'}';
}
int main(int argc,char** argv) {try {
    need(argc==6,"GRAPH FINAL_REPORT COVER(0|1) LANE(eager|u1) OUTPUT");
    const std::string cover_text=argv[3],lane_mode=argv[4];
    need((cover_text=="0"||cover_text=="1")&&(lane_mode=="eager"||lane_mode=="u1"),"invalid switches");
    const bool cover=cover_text=="1",u1=lane_mode=="u1";
    omp_set_dynamic(0);omp_set_num_threads(1);const auto start=Clock::now();
    // 外部输入必须检查格式、锚边范围和唯一性，避免无效状态进入数组访问。
    std::ifstream input(argv[1]);need(bool(input),"graph missing");std::string line;
    std::vector<std::pair<int,int>> edges;
    while(std::getline(input,line)) {if(line.empty()||line[0]=='#'||line[0]=='%')continue;
        std::istringstream row(line);int u,v;need(bool(row>>u>>v),"graph row");edges.emplace_back(u,v);}
    Graph graph;graph.Init_Graph(edges);const double graph_s=seconds(start);
    std::ifstream report(argv[2]);need(bool(report),"Final report missing");std::vector<int>A;bool found=false;
    while(std::getline(report,line)){std::istringstream row(line);std::string key;row>>key;
        if(key=="anchors"){need(!found,"multiple anchor rows");found=true;int e;while(row>>e)A.push_back(e);}}
    std::sort(A.begin(),A.end());need(found&&!A.empty()&&std::adjacent_find(A.begin(),A.end())==A.end(),"invalid anchors");
    for(int e:A)need(e>=0&&e<graph.m,"anchor outside graph");
    const size_t budget=A.size();
    // 初始 gain 与接受后的 gain 都由完整 truss 状态计算。
    atr::ExactTrussSimulator sim(graph);auto tick=Clock::now();auto state=sim.evaluate(A,true);
    const double initial_state_s=seconds(tick);const auto initial_f=state.total_gain;
    std::ofstream out(argv[5]);need(bool(out),"output missing");out<<std::setprecision(17);
    out<<"{\"event\":\"start\",\"edges\":"<<graph.m<<",\"budget\":"<<budget<<",\"cover\":"<<cover
       <<",\"candidate_domain\":\"fixed_old_partition_ehminus\""<<",\"diagnostics\":"<<atr::diagnostics_enabled<<",\"u1\":"<<u1<<",\"F\":"<<initial_f<<",\"graph_seconds\":"<<graph_s
       <<",\"initial_state_seconds\":"<<initial_state_s<<",\"A\":";json_vector(out,A);out<<"}\n";out.flush();
    size_t round=0,accepted=0;
    need(!cover,"raw adapter requires COVER=0");
    // 不设置额外轮数上限；当前候选族没有后端可接受方案时结束。
    for(;;++round) {
        const auto round_start=atr::diagnostic_now();
        auto index=cp::build_raw_retention_index(graph,A,state.trussness_after);
        const double build_s=diagnostic_seconds(round_start);
        auto result=ir::run(graph,A,state.trussness_after,*index,u1,
            [&](size_t attempt,size_t additions,long long new_units,long long balance,const auto& actions) {
#if ATR_DIAGNOSTICS
                out<<"{\"event\":\"decision\",\"round\":"<<round<<",\"attempt\":"<<attempt
                   <<",\"fields\":[1,0,"<<additions<<','<<new_units
                   <<",0,0,0,"<<balance<<"],\"lanes\":[],\"actions\":[";
                for(size_t j=0;j<actions.size();++j){if(j)out<<',';json_action(out,actions[j]);}out<<"]}\n";out.flush();
#endif

            },
            [&](size_t attempt,const auto& p) {
#if ATR_DIAGNOSTICS
                out<<"{\"event\":\"plan\",\"round\":"<<round<<",\"attempt\":"<<attempt
                   <<",\"feasible\":"<<p.feasible<<",\"LB\":"<<p.certified_lower_bound<<",\"I\":";
                json_vector(out,p.additions);out<<",\"R\":";json_vector(out,p.removals);out<<"}\n";out.flush();
#endif

            });
#if ATR_DIAGNOSTICS
        // 保留原日志字段与数值；未使用的历史 lane/curve 字段直接输出零。
        out<<"{\"event\":\"round_cost\",\"round\":"<<round<<",\"accepted\":"<<result.accepted
           <<",\"actions\":"<<0<<",\"chain\":"<<0<<",\"lanes\":"<<0
           <<",\"orders\":"<<index->population.orders<<",\"references\":"<<index->population.raw<<",\"branch_orders\":"<<0
           <<",\"resolved_lanes\":"<<0<<",\"lane_calls\":"<<0
           <<",\"curve_calls\":"<<0<<",\"searches\":"<<result.searches<<",\"states\":"<<0
           <<",\"build_seconds\":"<<build_s<<",\"analysis_seconds\":"<<0
           <<",\"lane_prepare_seconds\":"<<0<<",\"lane_oracle_seconds\":"<<0
           <<",\"curve_seconds\":"<<0<<",\"search_seconds\":"<<result.search_seconds
           <<",\"release_seconds\":"<<result.release_seconds<<",\"round_before_update_seconds\":"<<diagnostic_seconds(round_start)<<"}\n";out.flush();
#endif

        // 接受候选后仍核验 I/R/J 的预算、互斥性及实际增益，不用 H 代替真实 gain。
        if(!result.accepted)break;
        const auto& I=result.plan.additions;
        auto R=result.plan.removals;std::sort(R.begin(),R.end());std::vector<int>X;
        std::set_difference(A.begin(),A.end(),R.begin(),R.end(),std::back_inserter(X));
        auto J=cp::apply_portfolio_release_plan(A,result.plan);auto expected=X;expected.insert(expected.end(),I.begin(),I.end());
        std::sort(expected.begin(),expected.end());need(std::adjacent_find(expected.begin(),expected.end())==expected.end(),"duplicate next anchors");
        need(J==expected&&J.size()==budget&&I.size()==R.size()&&X.size()+R.size()==A.size(),"invalid exchange sets");
        for(int i:I)need(!std::binary_search(A.begin(),A.end(),i),"addition already anchored");
        tick=atr::diagnostic_now();auto next=sim.evaluate(J,true);const double update_s=diagnostic_seconds(tick);
        need(next.total_gain-state.total_gain>=result.plan.certified_lower_bound&&next.total_gain>state.total_gain,"invalid real improvement");
        // 新解状态供下一轮使用；删除后的 X 不再完整重算，仅保留真实交换增量。
        const auto delta=next.total_gain-state.total_gain;
#if ATR_DIAGNOSTICS
        out<<"{\"event\":\"exchange\",\"round\":"<<round<<",\"before\":"<<state.total_gain
           <<",\"after\":"<<next.total_gain<<",\"Delta\":"<<delta
           <<",\"LB\":"<<result.plan.certified_lower_bound<<",\"update_seconds\":"<<update_s
           <<",\"I\":";json_vector(out,I);out<<",\"R\":";json_vector(out,R);out<<",\"A\":";json_vector(out,J);out<<"}\n";out.flush();
#endif

        A=std::move(J);state=std::move(next);++accepted;
    }
    out<<"{\"event\":\"complete\",\"accepted_rounds\":"<<accepted<<",\"evaluated_rounds\":"<<round+1
       <<",\"F\":"<<state.total_gain<<",\"total_gain_over_initial\":"<<state.total_gain-initial_f
       <<",\"total_seconds\":"<<seconds(start)<<",\"A\":";
    json_vector(out,A);out<<"}\n";out.close();need(bool(out),"output write failed");return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
