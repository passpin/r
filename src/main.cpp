#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <asp/fs/std.hpp>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <set>
#include "queue.hpp"
using namespace geode::prelude;
namespace {
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
enum class Phase {idle, launch, pause, panel, count, result, settle};
struct Batch {
    Phase phase=Phase::idle;
    std::vector<fw::Test> tests;
    size_t i=0;
    fs::path folder,windows;
    std::set<fs::path> previous;
    PlayLayer* layer=nullptr;
    Clock::time_point start,next;
    void note(std::string s) {
        log::info("FW174 {}",s);
        if(!folder.empty()) std::ofstream(folder/"run.log",std::ios::app)<<s<<'\n';
    }
    void at(Phase p,int delay){
        phase=p;start=Clock::now();next=start+std::chrono::milliseconds(delay);
    }
    void stop(std::string s) {
        phase=Phase::idle; note(s);
        FLAlertLayer::create("FW174",s.c_str(),"OK")->show();
    }
} run;
bool hasText(CCNode* node,char const* text){
    if(auto label=typeinfo_cast<CCLabelBMFont*>(node))
        if(label->getString() && std::string(label->getString())==text)return true;
    if(auto kids=node->getChildren())for(auto obj:CCArrayExt<CCNode*>(kids))
        if(hasText(obj,text))return true;
    return false;
}
CCMenuItem* findItem(CCNode* node,bool panel) {
    if(!node||!node->isVisible())return nullptr;
    if(auto item=typeinfo_cast<CCMenuItem*>(node);item&&item->isEnabled()){
        if(panel ? item->getID()=="anticroom.antics-counter/antics-counter-button" :
                   hasText(item,"Count Macro")) return item;
    }
    if(auto kids=node->getChildren())for(auto obj:CCArrayExt<CCNode*>(kids))
        if(auto match=findItem(obj,panel))return match;
    return nullptr;
}
std::set<fs::path> results(){
    std::set<fs::path> paths;std::error_code ec;
    for(fs::directory_iterator it(run.windows,ec),end;!ec&&it!=end;it.increment(ec)){
        auto p=it->path();
        if(p.extension()==".json"&&p.filename().string().starts_with(run.tests[run.i].name+" "))paths.insert(p);
    }
    return paths;
}
void tick(){
    auto now=Clock::now();
    if(run.phase==Phase::idle||now<run.next)return;
    run.next=now+std::chrono::milliseconds(250);
    auto elapsed=std::chrono::duration_cast<std::chrono::seconds>(now-run.start).count();
    auto director=CCDirector::sharedDirector();
    auto scene=director->getRunningScene();
    if(!scene)return;
    std::error_code ec;
    if(fs::exists(run.folder/"STOP",ec))return run.stop("Stopped by STOP file.");
    if(run.layer && PlayLayer::get()!=run.layer){run.phase=Phase::idle;run.note("Scene left, stopped");return;}
    auto const& t=run.tests[run.i];
    if(elapsed>(run.phase==Phase::result?120:10))return run.stop("Timeout on "+t.name+". Check run.log. No test skipped.");
    switch(run.phase){
    case Phase::launch:{
        run.note("Opening "+t.name);
        auto level=GJGameLevel::create();
        if(!level)return run.stop("Cannot create test level.");
        level->m_levelName=t.name;level->m_levelString=t.data;
        level->m_levelType=GJLevelType::Editor;
        auto next=PlayLayer::scene(level,false);
        if(!next)return run.stop("Could not open test scene.");
        run.layer=PlayLayer::get();
        run.at(Phase::pause,100);
        director->replaceScene(next);break;
    }
    case Phase::pause:{
        auto p=PlayLayer::get();
        if(!p||!p->m_level||std::string(p->m_level->m_levelName.c_str())!=t.name)return run.stop("Unexpected level.");
        run.layer=p;run.note("Opening pause menu");run.at(Phase::panel,500);
        p->pauseGame(false);break;
    }
    case Phase::panel:
        if(auto b=findItem(scene,true)){
            run.note("Opening Antics");run.at(Phase::count,600);b->activate();
        }
        break;
    case Phase::count:
        if(auto b=findItem(scene,false)){
            run.previous=results();run.note("Count Macro "+t.name);
            run.at(Phase::result,750);b->activate();
        }
        break;
    case Phase::result:
        for(auto& p:results()){
            if(run.previous.contains(p))continue;
            std::ifstream in(p);
            std::string json((std::istreambuf_iterator<char>(in)),{});
            if(!fw::result(json,t.name))continue;
            run.note("Saved "+p.filename().string());
            run.at(Phase::settle,2000);break;
        }
        break;
    case Phase::settle:
        if(++run.i==run.tests.size())return run.stop("Batch finished. Check saved measurements.");
        run.at(Phase::launch,200);break;
    default:break;
    }
}
}
class $modify(FWBatchMenu,MenuLayer){
    bool init(){
        if(!MenuLayer::init())return false;
        auto menu=CCMenu::create();
        auto label=CCLabelBMFont::create("FW174","bigFont.fnt");label->setScale(.42f);
        auto key=CCMenuItemSpriteExtra::create(label,this,menu_selector(FWBatchMenu::onTests));
        menu->addChild(key);menu->setPosition({45,55});addChild(menu,100);
        return true;
    }
    void onTests(CCObject*){
        if(run.phase!=Phase::idle)return;
        auto path=Mod::get()->getSaveDir().toStdPath();
        if(path.isErr())return run.stop("Save directory unavailable.");
        run=Batch{};run.folder=path.unwrap();
        run.windows=run.folder.parent_path().parent_path().parent_path()/"geode-persistent"/"anticroom.antics-counter"/"windows";
        std::ifstream f(run.folder/"queue.txt");
        run.tests=fw::read(f);
        if(run.tests.empty())return run.stop("Missing or invalid queue.txt.");
        std::error_code ec;
        if(!fs::is_directory(run.windows,ec))return run.stop("Missing Antics results folder.");
        if(!Loader::get()->isModLoaded("anticroom.antics-counter"))return run.stop("Enable Antics first.");
        run.note("Starting batch");run.at(Phase::launch,200);
    }
};
void observeFrame174(bool batch);
class $modify(FWBatchScheduler,CCScheduler){
    static void onModify(auto& self){
        (void) self.setHookPriority("CCScheduler::update",Priority::VeryEarly);
    }
    void update(float dt){
        observeFrame174(run.phase!=Phase::idle);
        CCScheduler::update(dt);
        tick();
    }
};
