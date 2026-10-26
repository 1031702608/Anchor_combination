#pragma once

// 保留集队列：前半部计算安全上界，后半部分组、按需求解 DP，并按 H/serial 出队。
// 上界只用于排队与剪枝；最终保留集合必须由 RetentionLabelCompletion.h 精确求出。

#include <boost/multiprecision/cpp_int.hpp>
#include <limits>
#include <numeric>
#include "exchange/retention/RetentionLabelCompletion.h"

namespace atr { namespace retention_budget_upper {
namespace rl=retention_labels;
using Big=boost::multiprecision::cpp_int;
// 非负和溢出检查保护安全上界，不能因清理防御式代码而删除。
inline long long add(long long a,long long b) {
    rl::require(b>=0&&a<=std::numeric_limits<long long>::max()-b,"upper sum overflow/negative weight");
    return a+b;
}
inline long long total(const std::vector<long long>& weights) {
    long long sum=0;for(auto w:weights)sum=add(sum,w);return sum;
}
class Bounds {
    int b_;std::size_t words_;rl::Mask full_;
    const std::vector<rl::Mask>& labels_;
    using Fixed256=boost::multiprecision::uint256_t;
    using Fixed512=boost::multiprecision::uint512_t;
    static_assert(std::numeric_limits<Fixed256>::digits==256&&std::numeric_limits<Fixed512>::digits==512,
                  "unexpected fixed upper integer width");
    Big scale_=1;std::vector<Big> ratios_;
    Fixed256 scale256_=1;std::vector<Fixed256> ratios256_;
    Fixed512 scale512_=1;std::vector<Fixed512> ratios512_;
    int storage_bits_=0;
    struct Validated {int remaining;long long total;};
    // 统一验证权重、位集维度和 forced 的保留预算。
    Validated validate(const std::vector<long long>& weights,const rl::Mask& forced,int k) const {
        rl::require(weights.size()==labels_.size()+1&&forced.size()==words_&&
            rl::subset(forced,full_)&&k>=0&&k<=b_,"upper dimensions");
        const auto sum=total(weights);const int t=k-rl::count(forced);
        rl::require(t>=0,"upper infeasible forced budget");return {t,sum};
    }
    int remaining(const rl::Mask& label,const rl::Mask& forced) const {
        int d=0;for(std::size_t j=0;j<words_;++j)d+=__builtin_popcountll(label[j]&~forced[j]);return d;
    }
    template<class Number>
    long long shared_storage(const std::vector<long long>& weights,const rl::Mask& forced,int k,
                             const Number& scale,const std::vector<Number>& ratios) const {
        const auto checked=validate(weights,forced,k);const int t=checked.remaining;
        rl::require(!ratios.empty(),"shared upper not enabled");
        long long constant=weights.back();std::vector<Number> coefficients(b_);
        for(std::size_t j=0;j<labels_.size();++j) {
            const auto&s=labels_[j];const int d=remaining(s,forced);
            if(!d){constant=add(constant,weights[j]);continue;}
            
            // d>t 的标签也参与本界，不额外套用单标签界的过滤规则。
            const Number value=ratios[d]*weights[j];
            for(std::size_t word=0;word<words_;++word) {
                auto bits=s[word]&~forced[word];
                while(bits){const auto bit=__builtin_ctzll(bits);coefficients[word*64+bit]+=value;bits&=bits-1;}
            }
        }
        std::vector<Number> free;free.reserve(b_-rl::count(forced));
        for(int a=0;a<b_;++a)if(!(forced[a/64]>>(a%64)&1))free.push_back(std::move(coefficients[a]));
        std::sort(free.begin(),free.end(),[](const Number&a,const Number&b){return a>b;});
        Number value=0;for(int j=0;j<t;++j)value+=free[j];value=value/scale+constant;
        if(value>checked.total)return checked.total;
        rl::require(value>=0,"negative shared upper");return value.template convert_to<long long>();
    }
public:
    Bounds(int b,const std::vector<rl::Mask>& labels,bool enable_shared)
        :b_(b),words_(b>=0?(std::size_t(b)+63)/64:0),full_(words_,~std::uint64_t{0}),labels_(labels) {
        rl::require(b>=0,"negative upper budget");
        if(b%64)full_.back()=(std::uint64_t{1}<<(b%64))-1;
        for(const auto&s:labels_)rl::require(s.size()==words_&&rl::subset(s,full_)&&rl::count(s)>0,"upper label mask");
        if(enable_shared) {
            for(int d=1;d<=b_;++d) {
                const unsigned rem=(scale_%d).convert_to<unsigned>();
                scale_*=unsigned(d)/std::gcd(rem,unsigned(d));
            }
            // For total T<=LLONG_MAX, all coefficients and their partial sums are
            // <=scale*T; division before adding the constant gives a result <=T.
            // Compute scale dynamically and prove the width before any narrowing.
            const std::size_t weighted_bits=std::size_t(boost::multiprecision::msb(scale_))+1+63;
            if(weighted_bits<=256) {
                storage_bits_=256;scale256_=Fixed256(scale_);
                rl::require(Big(scale256_)==scale_,"fixed upper scale truncation");
                ratios256_.resize(std::size_t(b_)+1);
                for(int d=1;d<=b_;++d)ratios256_[d]=scale256_/d;
            } else if(weighted_bits<=512) {
                storage_bits_=512;scale512_=Fixed512(scale_);
                rl::require(Big(scale512_)==scale_,"fixed upper scale truncation");
                ratios512_.resize(std::size_t(b_)+1);
                for(int d=1;d<=b_;++d)ratios512_[d]=scale512_/d;
            } else {
                ratios_.resize(std::size_t(b_)+1);
                for(int d=1;d<=b_;++d)ratios_[d]=scale_/d;
            }
        }
    }
    // 单标签界：剩余名额足以补全该标签时才计入它的权重。
    long long individual(const std::vector<long long>& weights,const rl::Mask& forced,int k) const {
        const int t=validate(weights,forced,k).remaining;long long value=weights.back();
        for(std::size_t j=0;j<labels_.size();++j)
            if(remaining(labels_[j],forced)<=t)value=add(value,weights[j]);
        return value;
    }
    // 分摊界采用整数公倍数精确计算，避免浮点误差造成错误剪枝。
    long long shared(const std::vector<long long>& weights,const rl::Mask& forced,int k) const {
        if(storage_bits_==256)return shared_storage(weights,forced,k,scale256_,ratios256_);
        if(storage_bits_==512)return shared_storage(weights,forced,k,scale512_,ratios512_);
        return shared_storage(weights,forced,k,scale_,ratios_);
    }
    // 0 denotes dynamic storage, or a disabled shared bound.
    int storage_bits()const{return storage_bits_;}
};
}}

// 共享相同保留问题的求解结果，保留每个原始候选；按 H 及原 serial 次序逐个尝试。

#include <ctime>
#include <memory>
#include <optional>
#include <unordered_map>
#include <queue>
#include "exchange/retention/RetentionCandidates.h"

namespace atr { namespace certificate_portfolio { namespace sparse_key_order {
namespace rr=current_raw_retention;
namespace rl=atr::retention_labels;
namespace bu=atr::retention_budget_upper;
struct Statistics {
    std::size_t members=0,groups=0,solved=0,emitted=0,nonpositive_members=0;
    std::uint64_t branches=0,transitions=0;
    std::size_t refined=0,bound_a=0,bound_b=0,certified_groups=0;
    double bound_cpu_seconds=0;
};
class Queue {
    struct Member {
        long long B,upper;std::size_t model,serial;current_absolute_profile::Entry locator;
    };
    // 同组共享 (q,D,w)；q 为新增数、D 为必保留集合，w 为旧标签剩余权重。
    struct Group {
        rr::Key key;std::vector<Member> members;std::size_t at=0;
        bool known=false,bounded=false;long long retained=0,upper=0;rl::Mask kept;
    };
    struct Head {long long bound;std::size_t serial,group;};
    // 较大界先出；同值按原 serial 升序，不能任意替换同分候选。
    struct Lower {bool operator()(const Head&a,const Head&b) const {
        return a.bound!=b.bound?a.bound<b.bound:a.serial>b.serial;
    }};
    const rr::Labels& labels_;int b_,mode_;bool share_,lazy_,ready_=false;
    std::unique_ptr<rl::Tree> tree_;std::unique_ptr<bu::Bounds> bounds_;
    std::map<rr::Key,std::size_t> ids_;
    // Record 由 Interner 唯一创建，无别名指针；这里只查组号，组顺序仍由首次插入决定。
    std::unordered_map<std::shared_ptr<const sparse_keys::Record>,std::size_t> shared_ids_;
    std::shared_ptr<const sparse_keys::Context> shared_context_;
    int insertion_mode_=0;std::vector<Group> groups_;
    std::priority_queue<Head,std::vector<Head>,Lower> heap_;Statistics stats_;
    // 精确选 b-q 个旧锚边且包含 D；retained 是 w 得分，H=B+retained，不是后端 LB。
    void solve(Group& g) {
        rr::ca::require(!g.known&&bool(tree_),"queue solve lifecycle");
        auto w=g.key.weights;const auto constant=w.back();w.pop_back();
        auto result=tree_->solve(w,g.key.required,b_-g.key.q);
        rr::ca::require(result.best.score>=0,"queue infeasible raw proposal");
        g.known=true;g.retained=bu::add(constant,result.best.score);g.kept=std::move(result.best.kept);
        if(g.bounded)rr::ca::require(g.retained<=g.upper,"unsafe budget upper");
        if constexpr (atr::diagnostics_enabled) { ++stats_.solved;stats_.branches+=result.branches;stats_.transitions+=result.transitions; }
    }
    // 惰性细化只缩小安全界，不能代替最终精确 DP 保留集合。
    void refine(Group& g) {
        rr::ca::require(!g.known&&!g.bounded&&bool(bounds_),"bound lifecycle");
        const auto started=atr::diagnostic_clock();const auto& m=g.members.at(g.at);
        const int k=b_-g.key.q;long long upper;
        if(mode_&1){upper=bounds_->individual(g.key.weights,g.key.required,k);if constexpr (atr::diagnostics_enabled) ++stats_.bound_a;}
        else upper=bu::total(g.key.weights);
        if((mode_&2)&&!((mode_&1)&&bu::add(m.B,upper)<=labels_.units)) {
            upper=std::min(upper,bounds_->shared(g.key.weights,g.key.required,k));if constexpr (atr::diagnostics_enabled) ++stats_.bound_b;
        }
        g.bounded=true;g.upper=upper;if constexpr (atr::diagnostics_enabled) ++stats_.refined;
        if(bu::add(m.B,upper)<=labels_.units)if constexpr (atr::diagnostics_enabled) ++stats_.certified_groups;
        if constexpr (atr::diagnostics_enabled) stats_.bound_cpu_seconds+=double(atr::diagnostic_clock()-started)/CLOCKS_PER_SEC;
    }
    // 若界不超过当前旧单元数则该组剩余成员无正证书改进；否则只放当前组头。
    void push(std::size_t id) {
        const auto&g=groups_.at(id);if(g.at==g.members.size())return;
        const auto&m=g.members[g.at];const auto bound=g.known?bu::add(m.B,g.retained):
            (g.bounded?bu::add(m.B,g.upper):m.upper);
        rr::ca::require(bound<=m.upper,"queue exact/bounded value above upper");
        if(bound>labels_.units)heap_.push({bound,m.serial,id});
        else if constexpr (atr::diagnostics_enabled) stats_.nonpositive_members+=g.members.size()-g.at;
    }
public:
    Queue(const rr::Labels& labels,int b,bool share,bool lazy,int mode)
        :labels_(labels),b_(b),mode_(mode),share_(share),lazy_(lazy) {
        rr::ca::require(b>=0&&mode>=0&&mode<=3,"queue budget/mode");
        if(b)tree_=std::make_unique<rl::Tree>(b,labels.masks,labels.cover);
        if(mode&&lazy)bounds_=std::make_unique<bu::Bounds>(b,labels.masks,bool(mode&2));
    }
    // 普通键按值分组，只共享计算；members 保留每一个原始候选。
    void insert(rr::Item item) {
        rr::ca::require(insertion_mode_!=2,"mixed insertion representations");insertion_mode_=1;
        rr::ca::require(!ready_&&b_>0,"queue insert lifecycle");
        rr::ca::require(item.key.q>0&&item.key.q<=b_&&rl::count(item.key.required)<=b_-item.key.q,
                        "queue q/D feasibility");
        rr::ca::require(item.key.weights.size()==labels_.masks.size()+1,"queue label dimensions");
        rr::ca::require(item.upper==bu::add(item.B,bu::total(item.key.weights)),"queue upper accounting");
        std::size_t id=groups_.size();
        if(share_)id=ids_.try_emplace(item.key,id).first->second;
        if(id==groups_.size()){Group g;g.key=std::move(item.key);groups_.push_back(std::move(g));}
        groups_[id].members.push_back({item.B,item.upper,item.model,item.serial,item.locator});if constexpr (atr::diagnostics_enabled) ++stats_.members;
    }
    // 共享键必须来自本轮同一 intern 上下文，不能混入旧轮标签。
    void insert(sparse_keys::Item item) {
        rr::ca::require(!ready_&&b_>0&&bool(item.key),"shared queue insert lifecycle");
        rr::ca::require(insertion_mode_!=1,"mixed insertion representations");insertion_mode_=2;
        const auto& record=*item.key;const auto& key=record.key();
        rr::ca::require(record.context()->labels==&labels_,"shared key belongs to different labels");
        if(!shared_context_)shared_context_=record.context();
        rr::ca::require(shared_context_==record.context(),"multiple key interning contexts");
        rr::ca::require(key.q>0&&key.q<=b_&&rl::count(key.required)<=b_-key.q,"shared q/D feasibility");
        rr::ca::require(key.weights.size()==labels_.masks.size()+1,"shared label dimensions");
        rr::ca::require(item.upper==item.B+record.sum(),"shared upper accounting");
        std::size_t id=groups_.size();
        if(share_)id=shared_ids_.try_emplace(item.key,id).first->second;
        if(id==groups_.size()){Group g;g.key=key;groups_.push_back(std::move(g));}
        groups_[id].members.push_back({item.B,item.upper,item.model,item.serial,item.locator});if constexpr (atr::diagnostics_enabled) ++stats_.members;
    }
    // 组内 B 降序、serial 升序；无论 lazy 与否，每组都执行 push。
    void prepare() {
        rr::ca::require(!ready_,"queue prepared twice");ready_=true;if constexpr (atr::diagnostics_enabled) stats_.groups=groups_.size();
        for(std::size_t j=0;j<groups_.size();++j) {
            auto&g=groups_[j];std::sort(g.members.begin(),g.members.end(),[](const Member&a,const Member&b){
                return a.B!=b.B?a.B>b.B:a.serial<b.serial;});
            if(!lazy_)solve(g);
            push(j);
        }
    }
    // 未精确求解的组细化后重新入堆；只发出精确 H 已居堆顶的候选。
    std::optional<rr::Selection> next() {
        rr::ca::require(ready_,"queue not prepared");
        while(!heap_.empty()) {
            const auto head=heap_.top();heap_.pop();auto&g=groups_.at(head.group);
            if(!g.known) {
                if(mode_&&!g.bounded)refine(g);else solve(g);
                push(head.group);continue;
            }
            const auto m=g.members.at(g.at++);
            rr::ca::require(head.serial==m.serial&&head.bound==bu::add(m.B,g.retained),"stale queue head");
            rr::Item item{g.key,m.B,m.upper,m.model,m.serial,m.locator};
            rr::Selection result{true,head.bound,std::move(item),g.kept};if constexpr (atr::diagnostics_enabled) ++stats_.emitted;push(head.group);return result;
        }
        return std::nullopt;
    }
    const Statistics& statistics()const{return stats_;}
};
}}}
