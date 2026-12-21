#include "../src/queue.hpp"
#include <sstream>
#include <cassert>
int main(){
    std::stringstream q;
    assert(fw::read(q).empty());
    q.clear();
    for(auto p:{"Free","One","F-1","F1","F-16","F16","Base"})
        q<<"FW174"<<p<<" H4sI"<<std::string(200,'a')<<"\n";
    assert(fw::read(q).size()==7);
    std::stringstream bad(q.str()+"extra");
    assert(fw::read(bad).empty());
    std::string s=R"({"level": "FW174One", "marks": [], "measured": 0})";
    assert(fw::result(s,"FW174One"));
    assert(!fw::result(s,"FW174Free"));
    assert(!fw::result(s.substr(0,s.size()-1),"FW174One"));
}
