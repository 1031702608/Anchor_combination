#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <chrono>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>
#ifndef ATR_HELPER_REFERENCE_CHECK
#define ATR_HELPER_REFERENCE_CHECK 0
#endif
#ifndef ATR_HELPER_WORK_STATS
#define ATR_HELPER_WORK_STATS 0
#endif
#if ATR_HELPER_REFERENCE_CHECK
#include "AnchorReplacementReference.h"
#endif

namespace atr { namespace anchor_replacement {
struct Triangle { std::vector<int> positions,helpers,required; };
struct Choice {
    std::vector<int> helpers,promoted,required;
    bool improved() const {return !helpers.empty()&&promoted.size()>helpers.size();}
};
// Compiled out of normal builds; exposed for the separate work-count test.
struct WorkStats {
    std::uint64_t calls=0,memo_hits=0,memo_exact_positions=0,initial_pairs=0,
        updated_pairs=0,credited_skips=0,initial_unscored_skips=0,extra_only_updates=0,
        required_triangles=0,required_groups=0,required_ids=0,
        initial_bound_skips=0,initial_unit_pairs=0,initial_checked_pairs=0,
        index_ns=0,choose_ns=0,select_ns=0,memo_lookup_ns=0,memo_save_ns=0;
};
inline WorkStats& work_stats(){static WorkStats value;return value;}
#if ATR_HELPER_WORK_STATS
struct WorkTimer {
    std::uint64_t& sum;std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now();
    explicit WorkTimer(std::uint64_t& value):sum(value){}
    ~WorkTimer(){sum+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();}
};
#endif

class Index {
    const std::vector<int>& edges_;
    int threshold_;
    std::vector<Triangle> triangles_;
    std::vector<int> helpers_;
    std::vector<int> edge_slots_;
    struct Links {
        int count=0,required_group=-1;
        std::array<int,2> helper{};
        std::array<std::array<int,3>,2> pair{};
    };
    std::vector<Links> links_;
    std::vector<int> pair_helpers_; // Core-major private IDs keep per-core score scans local; helper order is unchanged.
    std::vector<std::vector<int>> required_incident_,helper_incident_,helper_triangles_;
    std::vector<int> required_ids_;
    std::vector<std::vector<int>> required_groups_;
    // Exact whole-model upper bound on one helper's initial base support at each core.
    std::vector<std::size_t> maximum_base_;
#if ATR_HELPER_REFERENCE_CHECK
    std::unique_ptr<anchor_replacement_reference::Index> reference_;
#endif
    static void need(bool ok,const char* what){if(!ok)throw std::logic_error(what);}
    static std::uint64_t mix(std::uint64_t v) {
        v=(v^(v>>30))*0xbf58476d1ce4e5b9ULL;
        v=(v^(v>>27))*0x94d049bb133111ebULL;
        return v^(v>>31);
    }
    int position(int edge) const {
        if(edge_slots_.empty()) {
            const auto it=std::lower_bound(edges_.begin(),edges_.end(),edge);
            return it!=edges_.end()&&*it==edge?int(it-edges_.begin()):-1;
        }
        std::size_t slot=mix(std::uint64_t(edge))&(edge_slots_.size()-1);
        while(edge_slots_[slot]>=0) {
            const int p=edge_slots_[slot];if(edges_[p]==edge)return p;
            slot=(slot+1)&(edge_slots_.size()-1);
        }
        return -1;
    }

public:
    Index(const std::vector<int>& edges,int threshold,std::vector<Triangle> triangles)
        :edges_(edges),threshold_(threshold),triangles_(std::move(triangles)),
         links_(triangles_.size()),required_incident_(edges.size()),helper_incident_(edges.size()),
         maximum_base_(edges.size()) {
#if ATR_HELPER_WORK_STATS
        WorkTimer timer(work_stats().index_ns);
#endif
        // One lookup table per fixed model; small models retain binary search.
        if(edges_.size()>=64) {
            std::size_t slots=1;while(slots<2*edges_.size())slots*=2;
            edge_slots_.assign(slots,-1);
            for(std::size_t pos=0;pos<edges_.size();++pos) {
                std::size_t slot=mix(std::uint64_t(edges_[pos]))&(slots-1);
                while(edge_slots_[slot]>=0) {
                    need(edges_[edge_slots_[slot]]!=edges_[pos],"duplicate core edge");
                    slot=(slot+1)&(slots-1);
                }
                edge_slots_[slot]=int(pos);
            }
        }
        for(const auto& t:triangles_) {
            helpers_.insert(helpers_.end(),t.helpers.begin(),t.helpers.end());
            required_ids_.insert(required_ids_.end(),t.required.begin(),t.required.end());
        }
        std::sort(helpers_.begin(),helpers_.end());
        helpers_.erase(std::unique(helpers_.begin(),helpers_.end()),helpers_.end());
        std::sort(required_ids_.begin(),required_ids_.end());
        required_ids_.erase(std::unique(required_ids_.begin(),required_ids_.end()),required_ids_.end());
        helper_triangles_.resize(helpers_.size());
        std::map<std::vector<int>,int> groups;
        std::vector<std::uint64_t> keys;
        for(std::size_t t=0;t<triangles_.size();++t) {
            const auto& tri=triangles_[t];auto& link=links_[t];
            need(!tri.positions.empty()&&tri.positions.size()<=3&&tri.helpers.size()<=2,"invalid helper triangle");
            for(int p:tri.positions) {
                if(!tri.required.empty())required_incident_.at(p).push_back(int(t));
                if(!tri.helpers.empty())helper_incident_.at(p).push_back(int(t));
            }
            if(!tri.required.empty()) {
                auto ids=tri.required;std::sort(ids.begin(),ids.end());
                ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
                auto inserted=groups.emplace(ids,int(required_groups_.size()));
                link.required_group=inserted.first->second;
                if(inserted.second) {
                    std::vector<int> compressed;
                    for(int a:ids)compressed.push_back(std::lower_bound(required_ids_.begin(),required_ids_.end(),a)-required_ids_.begin());
                    required_groups_.push_back(std::move(compressed));
                }
            }
            link.count=tri.helpers.size();
            for(int j=0;j<link.count;++j) {
                const int h=std::lower_bound(helpers_.begin(),helpers_.end(),tri.helpers[j])-helpers_.begin();
                link.helper[j]=h;helper_triangles_[h].push_back(int(t));
                for(int p:tri.positions)keys.push_back((std::uint64_t(p)<<32)|std::uint32_t(h));
            }
        }
        std::sort(keys.begin(),keys.end());keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
        pair_helpers_.reserve(keys.size());
        for(auto key:keys)pair_helpers_.push_back(int(std::uint32_t(key)));
        std::vector<std::size_t> pair_possible(keys.size());
        for(std::size_t t=0;t<triangles_.size();++t) {
            const auto& tri=triangles_[t];auto& link=links_[t];
            for(int j=0;j<link.count;++j)for(std::size_t k=0;k<tri.positions.size();++k) {
                const auto key=(std::uint64_t(tri.positions[k])<<32)|std::uint32_t(link.helper[j]);
                const int pair=std::lower_bound(keys.begin(),keys.end(),key)-keys.begin();
                link.pair[j][k]=pair;
                if(link.count==1) {
                    const auto possible=++pair_possible[pair];
                    auto& maximum=maximum_base_[tri.positions[k]];
                    maximum=std::max(maximum,possible);
                }
            }
        }
#if ATR_HELPER_REFERENCE_CHECK
        std::vector<anchor_replacement_reference::Triangle> r;
        for(const auto& t:triangles_)r.push_back({t.positions,t.helpers,t.required});
        reference_=std::make_unique<anchor_replacement_reference::Index>(edges_,threshold_,std::move(r));
#endif
    }

    class Cursor {
        const Index& x_;
        std::uint64_t path_=0,call_=0,step_=0;
        std::vector<std::uint64_t> active_,role_epoch_,pair_epoch_,deficit_epoch_,
            extra_epoch_,selected_,touched_,dirty_,changed_,deficit_step_,live_epoch_,credited_,
            required_triangle_seen_,required_group_seen_,required_id_seen_;
        std::vector<int> role_count_,base_count_,deficit_,extra_,score_,live_slot_;
        std::vector<std::vector<int>> live_pairs_,extra_pairs_;
        std::vector<std::uint64_t> version_;
        // Scratch belongs to this cursor, never to returned Choice objects.
        std::vector<int> inputs_,original_deficits_,seen_helpers_,promoted_positions_,
            chosen_helpers_,dirty_helpers_,changed_positions_;
        std::vector<std::pair<int,int>> extra_changed_; // position, pair changed in this greedy step

        // Memoization lives only as long as this fixed model. Hashes find possible
        // matches; exact membership, deficits and incoming D authorize every hit.
        struct Memo {
            std::uint64_t hash1,hash2;
            int count,order_offset,order_size,data_offset,input_count,required_count,
                helper_count,promoted_count,out_required_count;
        };
        // Three contiguous buffers avoid one heap node and several vector
        // allocations for every saved suffix, and keep candidate allocations
        // separate from temporary reuse records.
        std::vector<Memo> memo_;
        std::vector<int> memo_slots_,memo_data_;
        const std::vector<int>* memo_order_=nullptr;
        int saved_order_offset_=-1;
        std::size_t memo_limit_,memo_entry_limit_=0,memo_int_limit_=0;
        void prepare_memo() {
            if(!memo_slots_.empty()||memo_limit_<1024)return;
            memo_entry_limit_=std::min<std::size_t>(131072,std::max<std::size_t>(64,x_.edges_.size()*32));
            memo_entry_limit_=std::min(memo_entry_limit_,memo_limit_/(sizeof(Memo)+64));
            std::size_t slots=1;while(slots<2*memo_entry_limit_)slots*=2;
            const auto fixed=slots*sizeof(int)+memo_entry_limit_*sizeof(Memo);
            if(fixed>=memo_limit_){memo_entry_limit_=0;return;}
            memo_int_limit_=(memo_limit_-fixed)/sizeof(int);
            memo_slots_.assign(slots,-1);memo_.reserve(memo_entry_limit_);memo_data_.reserve(memo_int_limit_);
        }
        bool can_save_memo() const {
            return memo_order_&&memo_limit_>=1024&&(memo_slots_.empty()||
                (memo_.size()<memo_entry_limit_&&memo_data_.size()<memo_int_limit_));
        }
        void save_memo(const std::vector<int>& inputs,const std::vector<int>& deficits,
                const std::vector<int>& required,const Choice& out) {
            prepare_memo();if(memo_slots_.empty()||memo_.size()>=memo_entry_limit_)return;
            const auto extra=2*inputs.size()+required.size()+out.helpers.size()+out.promoted.size()+out.required.size()
                +(saved_order_offset_<0?memo_order_->size():0);
            if(extra>memo_int_limit_-memo_data_.size())return;
            if(saved_order_offset_<0) {
                saved_order_offset_=memo_data_.size();
                memo_data_.insert(memo_data_.end(),memo_order_->begin(),memo_order_->end());
            }
            const int offset=memo_data_.size();
            for(std::size_t j=0;j<inputs.size();++j){memo_data_.push_back(inputs[j]);memo_data_.push_back(deficits[j]);}
            for(const auto* v:{&required,&out.helpers,&out.promoted,&out.required})
                memo_data_.insert(memo_data_.end(),v->begin(),v->end());
            const int id=memo_.size();
            memo_.push_back(Memo{hash1_,hash2_,active_count_,saved_order_offset_,int(memo_order_->size()),offset,
                int(inputs.size()),int(required.size()),int(out.helpers.size()),int(out.promoted.size()),int(out.required.size())});
            std::size_t slot=hash1_&(memo_slots_.size()-1);
            while(memo_slots_[slot]>=0)slot=(slot+1)&(memo_slots_.size()-1);
            memo_slots_[slot]=id;
        }
        int active_count_=0;
        std::uint64_t hash1_=0,hash2_=0;
        int contribution(int pair) const {
            return (pair_epoch_[pair]==path_?base_count_[pair]:0)
                +(extra_epoch_[pair]==call_?extra_[pair]:0);
        }
        void touch_helper(int h) {
            if(touched_[h]!=call_){touched_[h]=call_;score_[h]=0;}
        }
        bool same_suffix(const Memo& saved) const {
            const int cut=saved.order_size-saved.count;
            const auto pos=[&](int j){return memo_data_[saved.order_offset+j];};
            if(saved.count<=cut||std::size_t(saved.order_size)!=x_.edges_.size()) {
                for(int j=cut;j<saved.order_size;++j) {
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().memo_exact_positions;
                    if(!active(pos(j)))return false;
                }
            } else {
                for(int j=0;j<cut;++j) {
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().memo_exact_positions;
                    if(active(pos(j)))return false;
                }
            }
            return true;
        }
        const Memo* find_memo(const std::vector<int>& inputs,const std::vector<int>& required) const {
            if(memo_slots_.empty())return nullptr;
            std::size_t slot=hash1_&(memo_slots_.size()-1);
            while(memo_slots_[slot]>=0) {
                const auto& m=memo_[memo_slots_[slot]];
                if(m.hash1==hash1_&&m.hash2==hash2_&&m.count==active_count_&&
                    m.input_count==int(inputs.size())&&m.required_count==int(required.size())) {
                    bool same=true;int offset=m.data_offset;
                    for(int p:inputs) {
                        if(memo_data_[offset]!=p||memo_data_[offset+1]!=deficit_[p]){same=false;break;}
                        offset+=2;
                    }
                    if(same&&std::equal(required.begin(),required.end(),memo_data_.begin()+offset)&&same_suffix(m))return &m;
                }
                slot=(slot+1)&(memo_slots_.size()-1);
            }
            return nullptr;
        }
        Choice restore_memo(const Memo& m)const {
            Choice out;auto it=memo_data_.begin()+m.data_offset+2*m.input_count+m.required_count;
            out.helpers.assign(it,it+m.helper_count);it+=m.helper_count;
            out.promoted.assign(it,it+m.promoted_count);it+=m.promoted_count;
            out.required.assign(it,it+m.out_required_count);return out;
        }
        struct Node {int score,helper;std::uint64_t version;};
        struct Worse {
            bool operator()(const Node&a,const Node&b)const {
                return a.score!=b.score?a.score<b.score:a.helper>b.helper;
            }
        };
        struct ReusableQueue : std::priority_queue<Node,std::vector<Node>,Worse> {
            void clear(){this->c.clear();}
        };
        ReusableQueue queue_;
        Choice select(const std::vector<int>& inputs,const std::vector<int>& required) {
#if ATR_HELPER_WORK_STATS
            WorkTimer timer(work_stats().select_ns);
#endif
            Choice out;out.required=required;
            auto& helpers=seen_helpers_;auto& promoted=promoted_positions_;auto& chosen=chosen_helpers_;
            helpers.clear();promoted.clear();chosen.clear();
            for(int p:inputs) {
                extra_pairs_[p].clear();
                if(live_epoch_[p]!=path_)continue;
                const auto& live=live_pairs_[p];
                if(live.empty())continue;
                // Logical relation counts remain comparable to the original loop;
                // actual visits are initial_unit_pairs + initial_checked_pairs.
                if constexpr(ATR_HELPER_WORK_STATS)work_stats().initial_pairs+=live.size();
                const auto credit=[&](int pair) {
                    if constexpr(ATR_HELPER_REFERENCE_CHECK)
                        need(contribution(pair)==base_count_[pair]&&base_count_[pair]>=deficit_[p],
                             "initial helper qualification invariant");
                    const int h=x_.pair_helpers_[pair];
                    if(touched_[h]!=call_){touch_helper(h);helpers.push_back(h);}
                    ++score_[h];credited_[pair]=call_;
                };
                // Every live pair has positive base support, so a unit deficit is met.
                if(deficit_[p]==1) {
                    if constexpr(ATR_HELPER_WORK_STATS)work_stats().initial_unit_pairs+=live.size();
                    for(int pair:live)credit(pair);
                } else if(std::size_t(deficit_[p])>x_.maximum_base_[p]) {
                    // No active subset can exceed the whole-model per-helper bound.
                    // These zero initial scores can still rise in the unchanged greedy updates.
                    if constexpr(ATR_HELPER_WORK_STATS) {
                        work_stats().initial_bound_skips+=live.size();
                        work_stats().initial_unscored_skips+=live.size();
                    }
                } else {
                    if constexpr(ATR_HELPER_WORK_STATS)work_stats().initial_checked_pairs+=live.size();
                    for(int pair:live) {
                        if(base_count_[pair]<deficit_[p]) {
                            if constexpr(ATR_HELPER_WORK_STATS)++work_stats().initial_unscored_skips;
                            continue;
                        }
                        credit(pair);
                    }
                }
            }
            auto& queue=queue_;queue.clear();
            for(int h:helpers) {
                ++version_[h];
                if(score_[h]>=2)queue.push({score_[h],h,version_[h]});
            }
            while(!queue.empty()) {
                const auto top=queue.top();queue.pop();const int h=top.helper;
                if(selected_[h]==call_||top.version!=version_[h])continue;
                need(top.score>=2,"unprofitable helper queued");
                selected_[h]=call_;chosen.push_back(h);
                const auto before=promoted.size();
                need(++step_!=0,"helper update epoch overflow");
                auto& dirty_helpers=dirty_helpers_;auto& changed_positions=changed_positions_;
                dirty_helpers.clear();changed_positions.clear();extra_changed_.clear();
                auto changed=[&](int p) {
                    if(changed_[p]!=step_){changed_[p]=step_;changed_positions.push_back(p);}
                };
                for(int t:x_.helper_triangles_[h]) {
                    const auto& tri=x_.triangles_[t];const auto& link=x_.links_[t];
                    if(role_epoch_[t]!=path_||role_count_[t]!=int(tri.positions.size()))continue;
                    int missing=0,jmissing=-1;
                    for(int j=0;j<link.count;++j)if(selected_[link.helper[j]]!=call_){++missing;jmissing=j;}
                    if(missing==0) {
                        for(int p:tri.positions)if(deficit_epoch_[p]==call_&&deficit_[p]>0) {
                            changed(p);deficit_step_[p]=step_;
                            if(--deficit_[p]==0)promoted.push_back(p);
                        }
                    } else if(missing==1) {
                        for(std::size_t k=0;k<tri.positions.size();++k) {
                            const int p=tri.positions[k];
                            if(deficit_epoch_[p]!=call_||deficit_[p]<=0)continue;
                            const int pair=link.pair[jmissing][k];
                            if(contribution(pair)==0)extra_pairs_[p].push_back(pair);
                            if(extra_epoch_[pair]!=call_){extra_epoch_[pair]=call_;extra_[pair]=0;}
                            ++extra_[pair];extra_changed_.emplace_back(p,pair);changed(p);
                        }
                    }
                }
                need(promoted.size()-before>=2,"replacement did not reduce anchor cost");
                const auto update=[&](int p,int pair) {
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().updated_pairs;
                    const int a=x_.pair_helpers_[pair];
                    if(selected_[a]==call_)return;
                    const bool old=credited_[pair]==call_;
                    // Deficit only decreases and helper contribution only grows
                    // within this call. A credited, still-deficient pair stays credited.
                    if(old&&deficit_[p]>0) {
                        if constexpr(ATR_HELPER_WORK_STATS)++work_stats().credited_skips;
                        if constexpr(ATR_HELPER_REFERENCE_CHECK)
                            need(contribution(pair)>=deficit_[p],"credited helper monotonicity");
                        return;
                    }
                    const bool now=deficit_[p]>0&&contribution(pair)>=deficit_[p];
                    if(old==now)return;
                    touch_helper(a);score_[a]+=int(now)-int(old);credited_[pair]=now?call_:0;
                    need(score_[a]>=0,"negative helper score");
                    if(dirty_[a]!=step_){dirty_[a]=step_;dirty_helpers.push_back(a);}
                };
                // A changed deficit can affect every pair at that position.
                for(int p:changed_positions) {
                    if(deficit_step_[p]!=step_)continue;
                    if(live_epoch_[p]==path_)for(int pair:live_pairs_[p])update(p,pair);
                    for(int pair:extra_pairs_[p])update(p,pair);
                }
                // Otherwise only the recorded extra contributions can change scores.
                // Repeated pairs see the same final contribution and cannot score twice.
                for(const auto& change:extra_changed_) {
                    const int p=change.first;
                    if(deficit_step_[p]==step_)continue;
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().extra_only_updates;
                    update(p,change.second);
                }
                for(int a:dirty_helpers) {
                    ++version_[a];
                    if(score_[a]>=2)queue.push({score_[a],a,version_[a]});
                }
            }
            if(chosen.empty())return out;
            for(int h:chosen)out.helpers.push_back(x_.helpers_[h]);
            std::sort(out.helpers.begin(),out.helpers.end());
            for(int p:promoted) {
                out.promoted.push_back(x_.edges_[p]);
                // Empty dependency lists were removed when building the index.
                // Union every enabled dependency exactly as before, but visit a
                // physical triangle, a shared label and an ID at most once.
                for(int t:x_.required_incident_[p]) {
                    if(required_triangle_seen_[t]==call_)continue;
                    required_triangle_seen_[t]=call_;
                    const auto& tri=x_.triangles_[t];const auto& link=x_.links_[t];
                    if(required_group_seen_[link.required_group]==call_)continue;
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().required_triangles;
                    bool enabled=true;
                    for(int q:tri.positions)enabled&=active(q);
                    for(int j=0;j<link.count;++j)enabled&=selected_[link.helper[j]]==call_;
                    if(!enabled)continue;
                    required_group_seen_[link.required_group]=call_;
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().required_groups;
                    for(int id:x_.required_groups_[link.required_group]) {
                        if constexpr(ATR_HELPER_WORK_STATS)++work_stats().required_ids;
                        if(required_id_seen_[id]!=call_) {
                            required_id_seen_[id]=call_;out.required.push_back(x_.required_ids_[id]);
                        }
                    }
                }
            }
            std::sort(out.promoted.begin(),out.promoted.end());
            std::sort(out.required.begin(),out.required.end());
            out.required.erase(std::unique(out.required.begin(),out.required.end()),out.required.end());
            need(out.improved(),"non-improving helper replacement");
            return out;
        }
        template<bool Positions=false,class Incoming,class Support>
        Choice compute(const Incoming& incoming,const std::vector<int>& required,Support support) {
#if ATR_HELPER_WORK_STATS
            WorkTimer timer(work_stats().choose_ns);
#endif
            if constexpr(ATR_HELPER_WORK_STATS)++work_stats().calls;
            if(incoming.size()<2||x_.helpers_.empty()){Choice out;out.required=required;return out;}
            need(++call_!=0,"helper check epoch overflow");
            auto& inputs=inputs_;inputs.clear();inputs.reserve(incoming.size());
            for(int input:incoming) {
                int p;
                if constexpr(Positions) {
                    p=input;
                    need(p>=0&&std::size_t(p)<x_.edges_.size(),"replacement position is not a core anchor");
                } else {
                    p=x_.position(input);
                    need(p>=0,"replacement input is not a core anchor");
                }
                const int d=x_.threshold_-support(p);
                need(d>0&&active(p),"replacement input lacks active support deficit");
                deficit_epoch_[p]=call_;deficit_[p]=d;inputs.push_back(p);
            }
            if(memo_order_) {
#if ATR_HELPER_WORK_STATS
                WorkTimer timer(work_stats().memo_lookup_ns);
#endif
                if(const auto* cached=find_memo(inputs,required)) {
                    if constexpr(ATR_HELPER_WORK_STATS)++work_stats().memo_hits;
                    return restore_memo(*cached);
                }
            }
            const bool can_save=can_save_memo();
            auto& original_deficits=original_deficits_;original_deficits.clear();
            if(can_save){original_deficits.reserve(inputs.size());for(int p:inputs)original_deficits.push_back(deficit_[p]);}
            auto out=select(inputs,required);
            if(can_save) {
#if ATR_HELPER_WORK_STATS
                WorkTimer timer(work_stats().memo_save_ns);
#endif
                save_memo(inputs,original_deficits,required,out);
            }
            return out;
        }
    public:
        explicit Cursor(const Index& x,std::size_t memo_limit=64u*1024u*1024u):x_(x),active_(x.edges_.size()),role_epoch_(x.triangles_.size()),
            pair_epoch_(x.pair_helpers_.size()),deficit_epoch_(x.edges_.size()),extra_epoch_(x.pair_helpers_.size()),
            selected_(x.helpers_.size()),touched_(x.helpers_.size()),dirty_(x.helpers_.size()),
            changed_(x.edges_.size()),deficit_step_(x.edges_.size()),live_epoch_(x.edges_.size()),credited_(x.pair_helpers_.size()),
            required_triangle_seen_(x.triangles_.size()),required_group_seen_(x.required_groups_.size()),required_id_seen_(x.required_ids_.size()),
            role_count_(x.triangles_.size()),base_count_(x.pair_helpers_.size()),deficit_(x.edges_.size()),extra_(x.pair_helpers_.size()),
            score_(x.helpers_.size()),live_slot_(x.pair_helpers_.size()),live_pairs_(x.edges_.size()),extra_pairs_(x.edges_.size()),
            version_(x.helpers_.size()),memo_limit_(memo_limit) {reset();}
        void reset() {
            need(++path_!=0,"helper path epoch overflow");active_count_=0;hash1_=hash2_=0;
            memo_order_=nullptr;saved_order_offset_=-1;
        }
        void reset(const std::vector<int>& order) {
            reset();need(order.size()<=x_.edges_.size(),"memo order exceeds fixed core");memo_order_=&order;
        }
        bool active(int p)const{return active_.at(p)==path_;}
        void set_active(int p,bool on) {
            need(active(p)!=on,"duplicate helper cursor transition");
            if(memo_order_&&(!on||active_count_>=int(memo_order_->size())||(*memo_order_)[memo_order_->size()-active_count_-1]!=p))
                memo_order_=nullptr;
            active_[p]=on?path_:0;active_count_+=on?1:-1;
            hash1_^=mix(std::uint64_t(p)+0x9e3779b97f4a7c15ULL);
            hash2_^=mix(std::uint64_t(p)+0xd1b54a32d192ed03ULL);
            for(int t:x_.helper_incident_.at(p)) {
                const auto& tri=x_.triangles_[t];const auto& link=x_.links_[t];
                if(role_epoch_[t]!=path_){role_epoch_[t]=path_;role_count_[t]=0;}
                const int n=tri.positions.size(),before=role_count_[t];
                role_count_[t]+=on?1:-1;
                need(role_count_[t]>=0&&role_count_[t]<=n,"helper triangle activity range");
                if(link.count!=1)continue;
                const int delta=(role_count_[t]==n)-(before==n);if(!delta)continue;
                for(std::size_t k=0;k<tri.positions.size();++k) {
                    const int pair=link.pair[0][k],q=tri.positions[k];
                    if(pair_epoch_[pair]!=path_){pair_epoch_[pair]=path_;base_count_[pair]=0;}
                    if(live_epoch_[q]!=path_){live_epoch_[q]=path_;live_pairs_[q].clear();}
                    auto& live=live_pairs_[q];const int old=base_count_[pair];base_count_[pair]+=delta;
                    need(base_count_[pair]>=0,"negative helper contribution");
                    if(old==0&&base_count_[pair]>0){live_slot_[pair]=live.size();live.push_back(pair);}
                    if(old>0&&base_count_[pair]==0) {
                        const int last=live.back(),slot=live_slot_[pair];live[slot]=last;live_slot_[last]=slot;live.pop_back();
                    }
                }
            }
        }
        template<class Incoming,class Support>
        Choice choose(const Incoming& incoming,const std::vector<int>& required,Support support) {
            auto out=compute<false>(incoming,required,support);
#if ATR_HELPER_REFERENCE_CHECK
            const auto expected=x_.reference_->choose(incoming,required,support,[&](int p){return active(p);});
            need(out.helpers==expected.helpers&&out.promoted==expected.promoted&&out.required==expected.required,
                 "optimized helper choice differs from frozen reference");
#endif
            return out;
        }
        // Position inputs preserve the caller's order and use the same scoring
        // and exact memo checks as edge-ID inputs.
        template<class Incoming,class Support>
        Choice choose_positions(const Incoming& incoming,const std::vector<int>& required,Support support) {
            auto out=compute<true>(incoming,required,support);
#if ATR_HELPER_REFERENCE_CHECK
            std::vector<int> edges;edges.reserve(incoming.size());
            for(int p:incoming) {
                need(p>=0&&std::size_t(p)<x_.edges_.size(),"replacement position is not a core anchor");
                edges.push_back(x_.edges_[p]);
            }
            const auto expected=x_.reference_->choose(edges,required,support,[&](int p){return active(p);});
            need(out.helpers==expected.helpers&&out.promoted==expected.promoted&&out.required==expected.required,
                 "position helper choice differs from frozen reference");
#endif
            return out;
        }
    };
    template<class Incoming,class Support,class Active>
    Choice choose(const Incoming& incoming,const std::vector<int>& required,Support support,Active active)const {
        Cursor cursor(*this);
        for(std::size_t p=0;p<edges_.size();++p)if(active(int(p)))cursor.set_active(int(p),true);
        return cursor.choose(incoming,required,support);
    }
};
}}
