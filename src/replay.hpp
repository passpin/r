#pragma once
#include "classic.hpp"
#include <cmath>
#include <istream>
#include <ostream>
#include <string>

namespace localcounter {
// An independent, deliberately simple full-reset replay format. Not Jade's format.
struct Step { float dt{}; bool half{}, last{}; };
struct Point { float x{},y{}; };
struct Recording {
    classic::Route inputs;
    std::vector<Step> steps;
    Point end;
};
constexpr size_t maxSteps=1'000'000, maxInputs=100'000;
inline bool valid(const Recording& r) {
    if(r.steps.empty()||r.steps.size()>maxSteps||r.inputs.empty()||r.inputs.size()>maxInputs||!classic::ordered(r.inputs)||!std::isfinite(r.end.x)||!std::isfinite(r.end.y)) return false;
    for(auto& s:r.steps) if(!std::isfinite(s.dt)||s.dt<=0.f||s.dt>.25f||s.half) return false;
    for(auto& e:r.inputs) if(e.tick>=r.steps.size()||e.phase!=0||e.streamA<1||e.streamA>3||e.streamB>1)return false;
    return true;
}
inline bool sameStep(Step a,Step b){return a.half==b.half&&a.last==b.last&&std::isfinite(a.dt)&&std::abs(a.dt-b.dt)<=1e-6f;}
inline bool endpoint(Point a,Point b,float tolerance=2.f){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::abs(a.x-b.x)<=tolerance&&std::abs(a.y-b.y)<=tolerance;}
inline bool write(std::ostream& out,const Recording& r){
    if(!valid(r))return false;
    out.precision(9);out<<"LOCALCOUNTER1\n"<<r.steps.size()<<' '<<r.inputs.size()<<' '<<r.end.x<<' '<<r.end.y<<'\n';
    for(auto& s:r.steps)out<<s.dt<<' '<<s.half<<' '<<s.last<<'\n';
    for(auto& e:r.inputs)out<<e.tick<<' '<<e.phase<<' '<<e.streamA<<' '<<e.streamB<<' '<<e.down<<'\n';
    return bool(out);
}
inline std::optional<Recording> read(std::istream& in){
    std::string magic;size_t n{},m{};Recording r;
    if(!(in>>magic>>n>>m>>r.end.x>>r.end.y)||magic!="LOCALCOUNTER1"||n==0||n>maxSteps||m==0||m>maxInputs)return {};
    r.steps.resize(n);r.inputs.resize(m);
    for(auto& s:r.steps)if(!(in>>s.dt>>s.half>>s.last))return {};
    for(auto& e:r.inputs)if(!(in>>e.tick>>e.phase>>e.streamA>>e.streamB>>e.down))return {};
    std::string junk;if(in>>junk)return {};
    if(!in.eof()||!valid(r))return {};return r;
}
// One candidate replay. The game adapter supplies real input delivery and observed endpoint.
class Replay {
    const Recording* recording_=nullptr;
    std::optional<classic::InputQueue> queue_;
    size_t tick_=0;
public:
    bool start(const Recording& r,classic::Route route){
        if(!valid(r)||!classic::ordered(route))return false;
        for(auto& e:route)if(e.tick>=r.steps.size())return false;
        recording_=&r;queue_.emplace(std::move(route));tick_=0;return true;
    }
    struct StepResult{bool ok;std::vector<classic::Event> events;};
    StepResult step(Step actual){
        if(!recording_||tick_>=recording_->steps.size()||!sameStep(recording_->steps[tick_],actual))return {false,{}};
        std::vector<classic::Event> events;while(auto e=queue_->takeDue(tick_,0))events.push_back(*e);
        ++tick_;return {true,std::move(events)};
    }
    bool atEnd()const{return recording_&&tick_==recording_->steps.size();}
    classic::Outcome finish(Point p)const{
        if(!atEnd()||!queue_->done())return classic::Outcome::Unknown;
        // A mismatched endpoint is not proof of collision; preserve uncertainty.
        return endpoint(p,recording_->end)?classic::Outcome::Pass:classic::Outcome::Unknown;
    }
};
}
