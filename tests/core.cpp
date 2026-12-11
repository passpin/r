#include "classic.hpp"
#include <iostream>
#include <cstdlib>
using namespace classic;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';std::exit(1);}}while(0)
int main(){
    Route r{{10,0,1,0,true},{12,0,2,0,true},{14,1,1,0,false}};
    CHECK(shifted(r,0,3)->at(1).tick==13); // cross different stream
    CHECK(!shifted(r,0,5)); // cannot cross same stream
    CHECK(shifted(r,0,4)); // same tick, earlier phase
    CHECK(!shifted(r,2,-5)); CHECK(!shifted(r,0,-11));
    Route tie{{10,1,1,0,true},{11,0,1,0,false}};
    CHECK(!shifted(tie,1,-1)); // phase would precede same-stream earlier event
    Route max{{UINT64_MAX,0,0,0,true}}; CHECK(!shifted(max,0,1));
    UpdateSchedule d; CHECK(d.record(1.f/240,2));CHECK(d.record(.25f,2));
    CHECK(!d.record(.01f,2));CHECK(!d.record(0,10));CHECK(!d.record(-.01f,10));
    CHECK(!d.record(.251f,10));CHECK(!d.record(INFINITY,10));CHECK(!d.record(NAN,10));
    CHECK(d.record(std::numeric_limits<float>::denorm_min(),10));
    InputQueue q(r);CHECK(!q.takeDue(9,0));CHECK(q.takeDue(10,0)==r[0]);
    CHECK(q.takeDue(14,0)==r[1]);CHECK(!q.takeDue(14,0));CHECK(q.takeDue(14,1)==r[2]);CHECK(q.done());q.reset();CHECK(!q.done());
    CHECK(nextOffset({},60)==0);CHECK(nextOffset({{0,Outcome::Pass}},60)==-1);
    CHECK(nextOffset({{0,Outcome::Pass},{-1,Outcome::Pass}},60)==1);
    CHECK(nextOffset({{0,Outcome::Pass}},60,1)==1);
    CHECK(!nextOffset({{0,Outcome::Fail}},60));
    ScanSession s;Route one{{100,0,1,0,true}};s.start(one,0);
    std::vector<int> sequence;
    while(auto job=s.next()){
        sequence.push_back(job->offset);CHECK(s.next()->token==job->token);CHECK(!s.record(job->token+1,Outcome::Pass));
        int n=job->offset; CHECK(s.record(job->token,n>=-2&&n<=3?Outcome::Pass:Outcome::Fail));
        CHECK(!s.record(job->token,Outcome::Pass));
    }
    CHECK(s.state()==State::Completed);CHECK(s.result()->earlier==2);CHECK(s.result()->later==3);CHECK(s.result()->width()==6);CHECK(s.result()->exact());
    s.start(one,0);auto first=s.next();CHECK(s.record(first->token,Outcome::Fail));CHECK(!s.next());CHECK(!s.result());
    s.start(one,0);first=s.next();s.cancel();CHECK(!s.record(first->token,Outcome::Pass));s.start(one,0);CHECK(s.next()->token!=first->token);
    s.start(one,0,3);while(auto job=s.next())CHECK(s.record(job->token,Outcome::Pass));CHECK(!s.result()->exact());CHECK(s.result()->width()>=3);
    s.start(one,0);while(auto job=s.next())CHECK(s.record(job->token,job->offset==0?Outcome::Pass:Outcome::Unknown));CHECK(!s.result()->exact());CHECK(s.result()->leftUnknown&&s.result()->rightUnknown);
    std::cout<<"PASS: event order, overflow, cadence, replay cursor, candidate order, asynchronous scan, stale callback, failure, cap, unknown\n";
    std::cout<<"Example trial order:";for(int n:sequence)std::cout<<' '<<n;std::cout<<"\nExample result: [-2,+3], width=6\n";
}
