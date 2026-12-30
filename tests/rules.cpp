// Compile the same integer-only methods used by the DayZ server.
// Enforce classes are public by default and end without a semicolon.
#include <cassert>
#include <cstdio>
#define class struct
#include "Rules.generated.hpp"
#undef class

int main() {
    DSGClock solo;
    assert(!solo.ConfigurePractice(0,50));
    assert(!solo.ConfigurePractice(33,50));
    assert(!solo.ConfigurePractice(4,-1));
    assert(!solo.ConfigurePractice(4,101));
    assert(solo.minimumDefenders==0);
    for (int minimum=1; minimum<=32; ++minimum) {
        for (int percent=0; percent<=100; ++percent) {
            assert(solo.ConfigurePractice(minimum,percent));
            for (int n=1; n<=32; ++n) {
                int d=solo.DefenceSize(n,6,2,3);
                assert(d>=1 && d<=n);
                int target=(n>minimum ? n-minimum : 0)*percent;
                assert((n-d)*100>=target && (n-d-1)*100<target);
            }
        }
    }
    assert(solo.ConfigurePractice(4,50));
    for (int n=1; n<=4; ++n) assert(solo.DefenceSize(n,6,2,3)==n);
    assert(solo.DefenceSize(5,6,2,3)==4);
    assert(solo.DefenceSize(6,6,2,3)==5);
    assert(solo.DefenceSize(32,6,2,3)==18);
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
    assert(c.DefenceSize(0,6,2,3)==0);
    for (int n=1; n<=2; ++n) {
        DSGClock pvp;
        int defenders=pvp.DefenceSize(n,6,2,3);
        assert(defenders==1);
        pvp.Tick(0,n,0,100,1000,50);
        pvp.Tick(100,n,0,100,1000,50);
        pvp.Tick(101,n,defenders,100,1000,50);
        assert(pvp.phase==2 && !pvp.outcome);
    }
    assert(c.DefenceSize(5,6,2,3)==2);
    assert(c.DefenceSize(7,6,2,3)==2);
    assert(c.DefenceSize(24,6,2,3)==6);
    assert(c.DefenceSize(24,6,2,5)==4);
    auto tick=[&](int t, int online, int d){ c.Tick(t,online,d,100,1000,50); };
    tick(0,0,0); assert(c.phase==0);
    tick(1,3,0); assert(c.phase==1);
    tick(98,1,0); assert(c.phase==1 && c.until==101);
    tick(99,0,0); assert(c.phase==0);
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
