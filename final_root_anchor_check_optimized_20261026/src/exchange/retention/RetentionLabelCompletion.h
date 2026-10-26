#pragma once
#include "common/Diagnostics.h"

// 精确保留集 DP：枚举交叉标签覆盖的激活子集，其余层叠标签用树形背包求解。

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <stdexcept>
#include <vector>

namespace atr { namespace retention_labels {
using Mask = std::vector<std::uint64_t>;
inline void require(bool test, const char* message) {
    if (!test) throw std::invalid_argument(message);
}
// 按高位字在前的整数值比较标签，稳定树节点顺序。
struct NumericLess {
    bool operator()(const Mask& a, const Mask& b) const {
        return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(), b.rend());
    }
};
inline int count(const Mask& a) {
    int n=0; for (auto x:a) n+=__builtin_popcountll(x); return n;
}
inline bool subset(const Mask& a, const Mask& b) {
    require(a.size()==b.size(), "mask dimensions");
    for (std::size_t i=0;i<a.size();++i) if (a[i]&~b[i]) return false;
    return true;
}
inline Mask unite(Mask a, const Mask& b) {
    require(a.size()==b.size(), "mask dimensions");
    for (std::size_t i=0;i<a.size();++i) a[i]|=b[i];
    return a;
}
inline bool crosses(const Mask& a, const Mask& b) {
    bool meet=false; for (std::size_t i=0;i<a.size();++i) meet=meet||(a[i]&b[i]);
    return meet&&!subset(a,b)&&!subset(b,a);
}
struct Value { long long score=-1; Mask kept; };
// 同分时找最低不同锚边位，优先保留该位，维持确定的 DP tie 规则。
inline bool better(const Value& a, const Value& b) {
    if (a.score!=b.score) return a.score>b.score;
    if (a.score<0) return false;
    for (std::size_t i=0;i<a.kept.size();++i) {
        const auto diff=a.kept[i]^b.kept[i];
        if (diff) return (a.kept[i]&(diff&(~diff+1)))!=0;
    }
    return false;
}
struct Result {
    Value best;
    std::uint64_t branches=0, transitions=0;
};

// 移出交叉覆盖标签后构成层叠族，补单点与全集建立父子结构。
class Tree {
    int b_; std::size_t words_; Mask full_;
    std::vector<Mask> labels_, nodes_;
    std::vector<int> cover_, node_label_, sizes_;
    std::vector<std::vector<int>> children_;
    int root_=-1;
public:
    Tree(int b, std::vector<Mask> labels, std::vector<int> cover)
        :b_(b),words_((b+63)/64),full_(words_,~std::uint64_t{0}),
         labels_(std::move(labels)),cover_(std::move(cover)) {
        require(b>0,"empty anchor universe");
        if (b%64) full_.back()=(std::uint64_t{1}<<(b%64))-1;
        std::vector<bool> removed(labels_.size(),false);
        for (int j:cover_) {require(j>=0&&std::size_t(j)<labels_.size()&&!removed[j],"cover identity");removed[j]=true;}
        std::map<Mask,int,NumericLess> unique;
        for (std::size_t j=0;j<labels_.size();++j) {
            require(labels_[j].size()==words_&&subset(labels_[j],full_)&&count(labels_[j])>0,"label mask");
            require(unique.emplace(labels_[j],int(j)).second,"duplicate label");
            if (!removed[j]) nodes_.push_back(labels_[j]);
        }
#if ATR_DIAGNOSTICS
        for (std::size_t i=0;i<nodes_.size();++i) for (std::size_t j=i+1;j<nodes_.size();++j)
            require(!crosses(nodes_[i],nodes_[j]),"uncovered crossing");
#endif
        for (int j=0;j<b_;++j) {Mask leaf(words_,0);leaf[j/64]|=std::uint64_t{1}<<(j%64);nodes_.push_back(leaf);}
        nodes_.push_back(full_);
        std::sort(nodes_.begin(),nodes_.end(),NumericLess{});
        nodes_.erase(std::unique(nodes_.begin(),nodes_.end()),nodes_.end());
        std::sort(nodes_.begin(),nodes_.end(),[](const Mask&a,const Mask&b){
            const int x=count(a),y=count(b);return x!=y?x<y:NumericLess{}(a,b);});
        children_.resize(nodes_.size());
        for (std::size_t i=0;i<nodes_.size();++i) {
            sizes_.push_back(count(nodes_[i]));
            auto found=unique.find(nodes_[i]);
            node_label_.push_back(found==unique.end()||removed[found->second]?-1:found->second);
            if (nodes_[i]==full_) {root_=i;continue;}
            int parent=-1;
            for (std::size_t j=i+1;j<nodes_.size();++j) if (subset(nodes_[i],nodes_[j])) {parent=j;break;}
            require(parent>=0,"missing parent");children_[parent].push_back(i);
        }
        require(root_>=0,"missing root");
    }
    // 精确保留 k 个旧锚边且包含 forced，记录得分和完整保留位集。
    Result solve(const std::vector<long long>& weights, const Mask& forced, int k) const {
        require(weights.size()==labels_.size()&&forced.size()==words_&&subset(forced,full_)&&k>=0&&k<=b_,"solve dimensions");
        for (auto x:weights) require(x>=0,"negative weight");
        Result out;
        auto evaluate=[&](const Mask& must,long long extra) {
            if constexpr (atr::diagnostics_enabled) ++out.branches;
            if (count(must)>k) return;
            std::vector<std::vector<Value>> tables(nodes_.size());
            for (std::size_t n=0;n<nodes_.size();++n) {
                auto& tab=tables[n];
                if (sizes_[n]==1) {
                    tab.resize(std::min(1,k)+1);
                    if (k) tab[1]={0,nodes_[n]};
                    if (!subset(nodes_[n],must)) tab[0]={0,Mask(words_,0)};
                } else {
                    tab={{0,Mask(words_,0)}};
                    for (int child:children_[n]) {
                        const auto& sub=tables[child];
                        std::vector<Value> next(std::min<std::size_t>(k,tab.size()+sub.size()-2)+1);
                        for (std::size_t a=0;a<tab.size();++a) if (tab[a].score>=0)
                            for (std::size_t c=0;c<sub.size();++c) if (sub[c].score>=0) {
                                if constexpr (atr::diagnostics_enabled) ++out.transitions;
                                if (a+c>std::size_t(k)) continue;
                                const auto& left=tab[a].kept;
                                const auto& right=sub[c].kept;
                                require(left.size()==right.size(),"mask dimensions");
                                const long long score=tab[a].score+sub[c].score;
                                auto& target=next[a+c];
                                if(score<target.score)continue;
                                // 虚拟并集完全复用 better 的 tie 规则，确定胜出后才物化位集。
                                if(score==target.score) {
                                    
                                    bool wins=false;
                                    for(std::size_t w=0;w<left.size();++w) {
                                        const auto word=left[w]|right[w];
                                        const auto diff=word^target.kept[w];
                                        if(diff) {
                                            wins=(word&(diff&(~diff+1)))!=0;
                                            break;
                                        }
                                    }
                                    if(!wins)continue;
                                }
                                target=Value{score,unite(left,right)};
                            }
                        tab.swap(next);
                    }
                }
                if (node_label_[n]>=0&&std::size_t(sizes_[n])<tab.size()&&tab[sizes_[n]].score>=0)
                    tab[sizes_[n]].score+=weights[node_label_[n]];
            }
            if (std::size_t(k)<tables[root_].size()&&tables[root_][k].score>=0) {
                auto v=tables[root_][k];v.score+=extra;
                if (better(v,out.best)) out.best=std::move(v);
            }
        };
        
        // 不设宽度截断，覆盖标签子集全部枚举；不激活分支在前。
        std::function<void(std::size_t,const Mask&,long long)> visit=
            [&](std::size_t at,const Mask& must,long long extra) {
                if (at==cover_.size()) {evaluate(must,extra);return;}
                const int j=cover_[at];
                visit(at+1,must,extra);
                visit(at+1,unite(must,labels_[j]),extra+weights[j]);
            };
        visit(0,forced,0);
        if (atr::diagnostics_enabled && out.best.score>=0) {
            // 输出必须同时满足名额、强制集合和实际激活权重。
            require(count(out.best.kept)==k&&subset(forced,out.best.kept),"invalid kept set");
            long long actual=0;
            for (std::size_t j=0;j<labels_.size();++j) if (subset(labels_[j],out.best.kept)) actual+=weights[j];
            require(actual==out.best.score,"activation accounting");
        }
        return out;
    }
};
}}
