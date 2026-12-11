#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <vector>

// Standalone implementation of observed Classic-style behavior, not Jade's ABI.
namespace classic {
struct Event {
    uint64_t tick{};
    uint32_t phase{}, streamA{}, streamB{};
    bool down{};
    bool operator==(const Event&) const = default;
};
using Route = std::vector<Event>;
inline auto timeKey(const Event& e) { return std::pair{e.tick,e.phase}; }
inline bool ordered(const Route& r) {
    return std::is_sorted(r.begin(),r.end(),[](const Event& a,const Event& b){return timeKey(a)<timeKey(b);});
}
// Observed in isLegalEventOrder: compare only matching stream keys; equal timing allowed.
// Field names are abstract, and overflow is rejected defensively.
inline std::optional<Route> shifted(const Route& r, size_t index, int delta) {
    if(index>=r.size() || !ordered(r)) return {};
    auto target=r[index];
    if(delta<0) {
        auto mag=uint64_t(-int64_t(delta));
        if(target.tick<mag) return {};
        target.tick-=mag;
    } else {
        if(target.tick>std::numeric_limits<uint64_t>::max()-uint64_t(delta)) return {};
        target.tick+=uint64_t(delta);
    }
    for(size_t i=0;i<r.size();++i) {
        if(i==index || r[i].streamA!=target.streamA || r[i].streamB!=target.streamB) continue;
        if(i<index && timeKey(r[i])>timeKey(target)) return {};
        if(i>index && timeKey(r[i])<timeKey(target)) return {};
    }
    auto copy=r; copy[index]=target;
    std::stable_sort(copy.begin(),copy.end(),[](const Event& a,const Event& b){return timeKey(a)<timeKey(b);});
    return copy;
}
class UpdateSchedule {
    std::vector<float> dt_;
public:
    bool record(float dt,size_t maxEntries) {
        if(!std::isfinite(dt)||dt<=0.f||dt>0.25f||dt_.size()>=maxEntries) return false;
        dt_.push_back(dt); return true;
    }
    const std::vector<float>& samples() const { return dt_; }
};
// A portable phase-aware replay queue; its API and layout are newly designed.
class InputQueue {
    Route events_; size_t cursor_=0;
public:
    explicit InputQueue(Route r):events_(std::move(r)) {if(!ordered(events_)) throw std::invalid_argument("unordered input");}
    std::optional<Event> takeDue(uint64_t tick,uint32_t phase) {
        if(cursor_==events_.size() || timeKey(events_[cursor_])>std::pair{tick,phase}) return {};
        return events_[cursor_++];
    }
    void reset(){cursor_=0;}
    bool done() const{return cursor_==events_.size();}
};
enum class Outcome { Pass, Fail, Unknown, Illegal };
using History=std::map<int,Outcome>;
inline bool passed(const History& h,int n){auto p=h.find(n);return p!=h.end()&&p->second==Outcome::Pass;}
// Candidate selection inspired by the observed baseline-first, alternating/biased scan
// in nextCandidateOffset. Intentionally not a byte-for-byte or ABI-equivalent port.
inline std::optional<int> nextOffset(const History& h,int limit,int preferred=0) {
    limit=std::clamp(limit,1,60);
    if(!h.contains(0)) return 0;
    if(!passed(h,0)) return {};
    int left=1,right=1;
    while(left<=limit&&passed(h,-left)) ++left;
    while(right<=limit&&passed(h,right)) ++right;
    if(left+right-1>limit) return {};
    auto open=[&](int n){return std::abs(n)<=limit&&!h.contains(n);};
    if(preferred==-1||preferred==1){
        int first=preferred==-1?-left:right, second=preferred==-1?right:-left;
        if(open(first)) return first;
        if(open(second)) return second;
        return {};
    }
    if(left<=right){if(open(-left)) return -left; if(open(right)) return right;}
    else {if(open(right)) return right; if(open(-left)) return -left;}
    return {};
}
struct Window {
    int earlier{},later{};
    bool leftBounded{},rightBounded{};
    bool leftUnknown{},rightUnknown{};
    int width()const{return earlier+later+1;}
    bool exact()const{return leftBounded&&rightBounded&&!leftUnknown&&!rightUnknown;}
};
struct TrialRequest {uint64_t token; int offset; Route route;};
enum class State { Idle, Running, Completed, BaselineFailed, Cancelled };
// Host-driven state machine: one outstanding game replay; old callbacks cannot complete a new run.
class ScanSession {
    Route route_; size_t index_=0; int limit_=60, preferred_=0;
    History history_; State state_=State::Idle; std::optional<TrialRequest> pending_;
    uint64_t serial_=0;
public:
    void start(Route route,size_t index,int limit=60,int preferred=0){
        if(!ordered(route)||index>=route.size())throw std::invalid_argument("invalid route/index");
        route_=std::move(route);index_=index;limit_=std::clamp(limit,1,60);preferred_=preferred;
        history_.clear();pending_.reset();state_=State::Running;
    }
    std::optional<TrialRequest> next(){
        if(state_!=State::Running)return {};
        if(pending_)return pending_;
        while(auto n=nextOffset(history_,limit_,preferred_)){
            auto candidate=shifted(route_,index_,*n);
            if(!candidate){history_[*n]=Outcome::Illegal;continue;}
            pending_=TrialRequest{++serial_,*n,std::move(*candidate)};
            return pending_;
        }
        state_=passed(history_,0)?State::Completed:State::BaselineFailed;
        return {};
    }
    bool record(uint64_t token,Outcome result){
        if(state_!=State::Running||!pending_||pending_->token!=token||result==Outcome::Illegal)return false;
        history_[pending_->offset]=result;pending_.reset();
        if(!passed(history_,0))state_=State::BaselineFailed;
        return true;
    }
    void cancel(){pending_.reset();state_=State::Cancelled;}
    State state()const{return state_;}
    const History& history()const{return history_;}
    std::optional<Window> result()const{
        if(state_!=State::Completed||!passed(history_,0))return {};
        Window w;
        while(passed(history_,-w.earlier-1))++w.earlier;
        while(passed(history_,w.later+1))++w.later;
        auto a=history_.find(-w.earlier-1), b=history_.find(w.later+1);
        auto bound=[&](auto p){return p!=history_.end()&&(p->second==Outcome::Fail||p->second==Outcome::Illegal);};
        w.leftBounded=bound(a);w.rightBounded=bound(b);
        w.leftUnknown=a!=history_.end()&&a->second==Outcome::Unknown;
        w.rightUnknown=b!=history_.end()&&b->second==Outcome::Unknown;
        return w;
    }
};
} // namespace classic
