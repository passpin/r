#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/binding/UILayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include "replay.hpp"
#include <fstream>
#include <filesystem>
#include <asp/fs/std.hpp>
using namespace geode::prelude;
using namespace localcounter;
namespace {
enum class Mode{Idle,Recording,Scanning};
struct Controller {
    PlayLayer* owner=nullptr; Mode mode=Mode::Idle;
    Recording route; classic::ScanSession scan; Replay replay;
    std::optional<classic::TrialRequest> job;
    size_t selected=0; uint64_t generation=0; bool resetting=false,injecting=false,inStep=false,stopRequested=false,queued=false;
    bool finishedResult=false; size_t tick=0; CCLabelBMFont* status=nullptr;
    void say(std::string const& s){log::info("Local Counter: {}",s);if(status)status->setString(s.c_str());}
    void cancel(std::string const& s){++generation;scan.cancel();mode=Mode::Idle;job.reset();queued=false;stopRequested=false;inStep=false;say(s);}
    void detach(){++generation;owner=nullptr;status=nullptr;mode=Mode::Idle;job.reset();queued=false;route={};selected=0;stopRequested=false;scan.cancel();}
} g;
std::filesystem::path routeFile(char const* name){auto p = (Mod::get()->getSaveDir()/name).toStdPath(); if(p.isErr()) return {}; return p.unwrap();}
Point point(PlayLayer* p){if(!p||!p->m_player1)return {NAN,NAN};auto v=p->m_player1->getPosition();return {v.x,v.y};}
bool dead(PlayLayer* p){return p&&((p->m_player1&&p->m_player1->m_isDead)||(p->m_player2&&p->m_player2->m_isDead));}
bool permitted(PlayLayer* p){return p&&p==g.owner&&p->m_isPracticeMode;}
void reset(PlayLayer* p){g.resetting=true;p->resetLevelFromStart();g.resetting=false;g.tick=0;}
void launch();
void complete(classic::Outcome outcome){
    if(g.mode!=Mode::Scanning||!g.job||g.queued)return;
    g.queued=true;auto gen=g.generation;auto token=g.job->token;
    Loader::get()->queueInMainThread([gen,token,outcome]{
        if(g.generation!=gen||g.owner!=PlayLayer::get()||g.mode!=Mode::Scanning||!g.job||g.job->token!=token)return;
        g.queued=false;g.scan.record(token,outcome);g.job.reset();launch();
    });
}
void launch(){
    if(!permitted(g.owner)){g.cancel("Use practice mode");return;}
    while(auto job=g.scan.next()){
        if(!g.replay.start(g.route,job->route)){g.scan.record(job->token,classic::Outcome::Unknown);continue;}
        g.job=std::move(job);g.say("Testing offset "+std::to_string(g.job->offset));reset(g.owner);return;
    }
    g.job.reset();g.mode=Mode::Idle;
    if(auto w=g.scan.result()){
        auto msg="Event "+std::to_string(g.selected+1)+": "+std::to_string(w->width())+(w->exact()?" steps":" steps (partial)");
        std::ofstream out(routeFile("results.tsv"),std::ios::app);out<<g.selected<<'\t'<<w->earlier<<'\t'<<w->later<<'\t'<<w->width()<<'\t'<<w->exact()<<'\n';
        g.say(msg);g.finishedResult=true;
    }else g.say("Baseline failed / timing mismatch");
}
void saveRecording(){
    g.mode=Mode::Idle;g.stopRequested=false;
    if(!valid(g.route)){g.say("Recording rejected (timing/input)");return;}
    std::error_code ec;auto dir = Mod::get()->getSaveDir().toStdPath(); if(dir.isErr()){g.say("Invalid save path");return;} std::filesystem::create_directories(dir.unwrap(),ec);if(ec){g.say("Save directory error");return;}
    std::ofstream out(routeFile("route.txt"));if(!write(out,g.route)){g.say("Save error");return;}
    g.selected=0;g.say("Saved "+std::to_string(g.route.inputs.size())+" inputs");
}
}
class $modify(LocalCounterPlay,PlayLayer) {
    void onEnterTransitionDidFinish(){
        PlayLayer::onEnterTransitionDidFinish();
        g.detach();g.owner=this;
        if(!m_uiLayer)return;
        auto menu=CCMenu::create();menu->setID("local-counter-controls");menu->setPosition({0,0});
        auto size=CCDirector::sharedDirector()->getWinSize();
        auto add=[&](char const* text,SEL_MenuHandler cb,float x){auto label=CCLabelBMFont::create(text,"bigFont.fnt");label->setScale(.38f);auto b=CCMenuItemSpriteExtra::create(label,this,cb);b->setPosition({x,size.height-42.f});menu->addChild(b);};
        add("REC",menu_selector(LocalCounterPlay::onRecord),32);add("STOP",menu_selector(LocalCounterPlay::onStop),77);add("LOAD",menu_selector(LocalCounterPlay::onLoad),125);add("NEXT",menu_selector(LocalCounterPlay::onNext),174);add("SCAN",menu_selector(LocalCounterPlay::onScan),221);
        g.status=CCLabelBMFont::create("Local Counter: practice only","bigFont.fnt");g.status->setScale(.30f);g.status->setAnchorPoint({0,0.5f});g.status->setPosition({10,size.height-57.f});menu->addChild(g.status);m_uiLayer->addChild(menu,100);
    }
    void onRecord(CCObject*){
        if(!permitted(this)){g.say("Enable practice mode first");return;}
        g.cancel("Starting recording");g.route={};g.selected=0;g.mode=Mode::Recording;reset(this);g.say("Recording; tap STOP before end");
    }
    void onStop(CCObject*){if(g.mode==Mode::Recording){g.stopRequested=true;}else if(g.mode==Mode::Scanning)g.cancel("Scan cancelled");}
    void onLoad(CCObject*){if(g.mode!=Mode::Idle)return;std::ifstream in(routeFile("route.txt"));if(auto r=read(in)){g.route=std::move(*r);g.selected=0;g.say("Loaded route (verify same level)");}else g.say("Invalid route.txt");}
    void onNext(CCObject*){if(g.mode==Mode::Idle&&!g.route.inputs.empty()){g.selected=(g.selected+1)%g.route.inputs.size();g.say("Selected input "+std::to_string(g.selected+1));}}
    void onScan(CCObject*){
        if(!permitted(this)||g.mode!=Mode::Idle||!valid(g.route)){g.say("Need practice mode + valid route");return;}
        ++g.generation;g.mode=Mode::Scanning;g.scan.start(g.route.inputs,g.selected,60);launch();
    }
    void destroyPlayer(PlayerObject* player,GameObject* object){
        PlayLayer::destroyPlayer(player,object);
        if(g.owner!=this||g.resetting||!dead(this))return;
        if(g.mode==Mode::Scanning)complete(classic::Outcome::Fail);
        else if(g.mode==Mode::Recording)g.cancel("Died; recording discarded");
    }
    void resetLevel(){if(g.owner==this&&!g.resetting&&g.mode!=Mode::Idle&&!g.queued)g.cancel("Manual reset; cancelled");PlayLayer::resetLevel();}
    void levelComplete(){if(g.owner==this&&g.mode==Mode::Scanning){complete(classic::Outcome::Unknown);return;}if(g.owner==this&&g.mode==Mode::Recording)g.cancel("Stop recording before level end");PlayLayer::levelComplete();}
    void onExit(){if(g.owner==this)g.detach();PlayLayer::onExit();}
};
class $modify(LocalCounterInput,GJBaseGameLayer) {
    void handleButton(bool down,int button,bool isPlayer1){
        if(static_cast<GJBaseGameLayer*>(g.owner)==this&&!g.resetting&&!g.injecting){
            if(g.mode==Mode::Scanning)return;
            if(g.mode==Mode::Recording){
                if(button<1||button>3||g.route.inputs.size()>=maxInputs){g.cancel("Unsupported input");}
                else g.route.inputs.push_back({g.tick,0,static_cast<uint32_t>(button),isPlayer1?1u:0u,down});
            }
        }
        GJBaseGameLayer::handleButton(down,button,isPlayer1);
    }
    void processCommands(float dt,bool half,bool last){
        if(static_cast<GJBaseGameLayer*>(g.owner)!=this||g.resetting||g.mode==Mode::Idle){GJBaseGameLayer::processCommands(dt,half,last);return;}
        if(!permitted(g.owner)){g.cancel("Practice mode required");GJBaseGameLayer::processCommands(dt,half,last);return;}
        if(g.mode==Mode::Recording){
            if(g.stopRequested){g.route.end=point(g.owner);saveRecording();GJBaseGameLayer::processCommands(dt,half,last);return;}
            if(half||!std::isfinite(dt)||dt<=0||dt>.25f||g.route.steps.size()>=maxSteps){g.cancel("Unsupported tick cadence");GJBaseGameLayer::processCommands(dt,half,last);return;}
            g.route.steps.push_back({dt,half,last});g.inStep=true;GJBaseGameLayer::processCommands(dt,half,last);g.inStep=false;++g.tick;return;
        }
        if(g.queued)return;
        if(g.replay.atEnd()){complete(g.replay.finish(point(g.owner)));return;}
        auto s=g.replay.step({dt,half,last});if(!s.ok){complete(classic::Outcome::Unknown);return;}
        g.injecting=true;for(auto& e:s.events)GJBaseGameLayer::handleButton(e.down,static_cast<int>(e.streamA),e.streamB!=0);g.injecting=false;
        GJBaseGameLayer::processCommands(dt,half,last);
    }
};
