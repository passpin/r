#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <asp/fs/std.hpp>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <filesystem>
#include <vector>
using namespace geode::prelude;
namespace {
struct Sample {
    unsigned render;
    char event;
    double dt,x,y,vy,warp;
    int object;
    float ox,oy;
};
struct Trace {
    PlayLayer* target=nullptr;
    unsigned render=0;
    bool frames=false,full=false;
    std::vector<Sample> data;
    std::string name;
    bool accepts(PlayLayer* p)const{return target && p==target && !full;}
    void add(char event,double dt=0,GameObject* obj=nullptr) {
        if(!target||full||!target->m_player1)return;
        auto p=target->m_player1;
        auto pos=p->getPosition();
        data.push_back({render,event,dt,pos.x,pos.y,p->m_yVelocity,target->m_gameState.m_timeWarp,
            obj?int(obj->m_objectID):-1,obj?obj->getPositionX():0.f,obj?obj->getPositionY():0.f});
        if(data.size()>=65536)full=true;
    }
    void flush(){
        if(data.empty())return;
        auto dir=Mod::get()->getSaveDir().toStdPath();
        if(dir.isErr())return;
        std::ofstream file(dir.unwrap()/"physics.tsv", std::ios::app);
        if(!file)return;
        file<<std::setprecision(17);
        for(auto const& e:data)file<<name<<'\t'<<e.render<<'\t'<<e.event<<'\t'<<e.dt<<'\t'<<e.x<<'\t'<<e.y<<'\t'<<e.vy<<'\t'<<e.warp<<'\t'<<e.object<<'\t'<<e.ox<<'\t'<<e.oy<<'\n';
        data.clear();
    }
} trace174;
bool eligible(PlayLayer* p) {
    if(!p||!p->m_level||p->m_level->m_levelType!=GJLevelType::Editor)return false;
    std::string name=p->m_level->m_levelName.c_str();
    return name=="Unnamed 174"||name.starts_with("FW174");
}
void state(PlayLayer* p){
    auto& tr=trace174;
    if(tr.target!=p){
        if(tr.target)tr.flush();
        tr=Trace{};
        if(!eligible(p))return;
        tr.target=p;tr.name=p->m_level->m_levelName.c_str();tr.data.reserve(65536);
        timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);
        double now=double(ts.tv_sec)+ts.tv_nsec/1e9;
        tr.add('S',(std::nextafter(now,INFINITY)-now)*1e12);
    }
    if(!tr.target || tr.full)return;
    ++tr.render;
    auto cbf=Loader::get()->getLoadedMod("syzzi.click_between_frames");
    bool enabled=cbf&&!cbf->getSettingValue<bool>("soft-toggle")&&!cbf->getSettingValue<bool>("click-on-steps");
    if(tr.render==1||enabled!=tr.frames){tr.frames=enabled;tr.add(enabled?'E':'O');}
    for(auto const& cmd:p->m_queuedButtons)if(cmd.m_button==PlayerButton::Jump)
        tr.add(cmd.m_isPush?'Q':'q',cmd.m_timestamp);
}
}
class $modify(FWObserveFrame,CCScheduler) {
    static void onModify(auto& self){
        (void) self.setHookPriority("CCScheduler::update",Priority::VeryEarly);
    }
    void update(float dt){
        auto p=PlayLayer::get();
        if(p!=trace174.target && !trace174.target && !eligible(p)) {CCScheduler::update(dt);return;}
        if(p)state(p);else if(trace174.target){trace174.flush();trace174=Trace{};}
        CCScheduler::update(dt);
        if(trace174.target && (trace174.render%120==0||trace174.full))trace174.flush();
    }
};
class $modify(FWObservePlayer,PlayerObject) {
    static void onModify(auto& self){
        (void) self.setHookPriority("PlayerObject::update",Priority::VeryLate);
    }
    void update(float dt){
        auto& tr=trace174;
        bool watch=tr.target&&!tr.full&&tr.target==PlayLayer::get()&&tr.target->m_player1==this;
        if(watch)tr.add('B',dt);
        PlayerObject::update(dt);
        if(watch&&tr.target==PlayLayer::get())tr.add('A',dt);
    }
};
class $modify(FWObserveInput,GJBaseGameLayer){
    void handleButton(bool down,int button,bool player1){
        if(trace174.target==this&&button==1&&player1)trace174.add(down?'P':'R');
        GJBaseGameLayer::handleButton(down,button,player1);
    }
};
class $modify(FWObservePlay,PlayLayer){
    void destroyPlayer(PlayerObject* player,GameObject* obj){
        if(trace174.accepts(this)&&player==m_player1)trace174.add('D',0,obj);
        PlayLayer::destroyPlayer(player,obj);
    }
    void resetLevel(){
        if(trace174.accepts(this))trace174.add('X');
        PlayLayer::resetLevel();
    }
    void levelComplete(){
        if(trace174.accepts(this))trace174.add('C');
        PlayLayer::levelComplete();
    }
    void onExit(){
        if(trace174.target==this){trace174.flush();trace174=Trace{};}
        PlayLayer::onExit();
    }
};
