#include "replay.hpp"
#include <sstream>
#include <cstdlib>
#include <iostream>
using namespace localcounter;
#define CHECK(x) do{if(!(x)){std::cerr<<"failed line "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
 Recording r{{{0,0,1,1,true},{2,0,1,1,false}},{{.004f,false,true},{.004f,false,true},{.004f,false,true}},{10,20}};
 CHECK(valid(r));std::stringstream s;CHECK(write(s,r));auto copy=read(s);CHECK(copy&&copy->inputs==r.inputs);
 Replay q;CHECK(q.start(r,r.inputs));auto a=q.step(r.steps[0]);CHECK(a.ok&&a.events.size()==1&&a.events[0].down);a=q.step(r.steps[1]);CHECK(a.ok&&a.events.empty());a=q.step(r.steps[2]);CHECK(a.ok&&a.events.size()==1&&!a.events[0].down);CHECK(q.atEnd());CHECK(q.finish({10,20})==classic::Outcome::Pass);CHECK(q.finish({100,20})==classic::Outcome::Unknown);
 CHECK(q.start(r,r.inputs));CHECK(!q.step({.006f,false,true}).ok);CHECK(!q.atEnd());CHECK(q.finish({10,20})==classic::Outcome::Unknown);
 auto bad=r;bad.steps[0].half=true;CHECK(!valid(bad));bad=r;bad.inputs[1].tick=3;CHECK(!valid(bad));CHECK(!q.start(r,bad.inputs));
 std::stringstream malformed("LOCALCOUNTER1\n999999999 2 1 2\n");CHECK(!read(malformed));
 std::cout<<"PASS: recording format, replay dispatch, cadence, endpoint, invalid inputs\n";
}
