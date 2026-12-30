// Compile the same integer-only methods used by the DayZ server.
// Enforce classes are public by default and end without a semicolon.
#include <cassert>
#include <cstdio>
#define class struct
#include "Rules.generated.hpp"
#undef class

int main() {
    DSGClock solo;
    solo.minimumPlayers=1;
    assert(solo.DefenceSize(1,6,2,3)==1);
    solo.Tick(0,1,0,100,1000,50); assert(solo.phase==1);
    solo.Tick(1,0,0,100,1000,50); assert(solo.phase==0);
    solo.Tick(10,1,0,100,1000,50);
    solo.Tick(110,1,0,100,1000,50); assert(solo.phase==2);
    solo.Tick(111,1,0,100,1000,50); assert(solo.outcome==1);
    DSGClock c;
    for (int n=3; n<=128; ++n) {
        int d=c.DefenceSize(n,6,2,3);
        assert(d>0 && n-d>d);
        assert(d==(n<=6 ? (n+1)/3 : (n+2)/4));
    }
    assert(c.DefenceSize(2,6,2,3)==0);
    assert(c.DefenceSize(5,6,2,3)==2);
    assert(c.DefenceSize(7,6,2,3)==2);
    assert(c.DefenceSize(24,6,2,3)==6);
    assert(c.DefenceSize(24,6,2,5)==4);
    auto tick=[&](int t, int online, int d){ c.Tick(t,online,d,100,1000,50); };
    tick(0,2,0); assert(c.phase==0);
    tick(1,3,0); assert(c.phase==1);
    tick(99,2,0); assert(c.phase==0);
    tick(110,6,0); tick(210,6,0);
    assert(c.phase==2 && c.roundNumber==1 && c.start==210);
    assert(c.Eligible(215,100,true)==310);
    assert(c.Eligible(310,100,true)==410);
    assert(c.Eligible(215,100,false)==315);
    DSGLife life;
    life.Assign(true);
    assert(life.defender && life.deployed);
    life.Lose(310);
    life.Lose(420);
    assert(!life.defender && !life.deployed && !life.CanSpawn(309) && life.CanSpawn(310));
    life.Assign(false);
    assert(!life.defender && !life.CanSpawn(600));
    DSGLife late;
    late.Lose(700);
    assert(!late.CanSpawn(699) && late.CanSpawn(700));
    tick(1209,1,1); assert(c.phase==2);
    tick(1210,4,0); assert(c.phase==3 && c.outcome==1);
    tick(1230,3,1); assert(c.outcome==1);
    tick(1260,3,0); assert(c.phase==4);
    tick(1261,3,0); assert(c.phase==0 && !c.outcome && !c.until);
    tick(1300,6,0); tick(1400,6,0); tick(2400,5,1);
    assert(c.roundNumber==2 && c.phase==3 && c.outcome==2);
    tick(2450,5,0); tick(2451,0,0); tick(2452,0,0);
    assert(c.phase==0 && !c.outcome);
    DSGDraw a,b;
    for (int i=0; i<10000; ++i) {
        int r=a.Next(100);
        assert(r>=0 && r<100 && r==b.Next(100));
        if (!i) assert(r==7);
    }
    std::puts("Shared integer rules passed: team sizes, phases, waves, cooldown, conversion, timer tie, reset and seeded draws");
}
