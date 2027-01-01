// Compile the same integer-only methods used by the DayZ server.
// Enforce classes are public by default and end without a semicolon.
#include <cassert>
#include <initializer_list>
#include <cstdio>
#define class struct
#include "Rules.generated.hpp"
#undef class

int main() {
    assert(DSGHudTiming::Warning(3999)==0);
    assert(DSGHudTiming::Warning(4000)==1);
    assert(DSGHudTiming::Warning(14999)==1);
    assert(DSGHudTiming::Warning(15000)==2);
    assert(DSGHudTiming::Warning(0)==0);

    DSGClock failure;
    failure.town=true;
    failure.phase=2;
    failure.captureAt=3000;
    failure.AbortRound(100);
    failure.AbortRound(200);
    assert(failure.phase==3 && failure.outcome==4 && !failure.captureAt);
    for (int t : {5099,5100,5300,5500,5700}) {
        failure.Tick(t,4,2,200,60000,1000);
        if (t==5099) assert(failure.phase==3);
        if (t==5100) assert(failure.phase==4);
        if (t==5300) assert(!failure.phase && !failure.outcome);
    }
    assert(failure.phase==2 && failure.roundNumber==1);

    // Seeds 1..4 cover each first draw exactly once.
    int night[4] = {}, day[4] = {};
    for (int seed=1; seed<=4; ++seed) {
        DSGDraw weather;
        weather.state=seed;
        day[weather.WeatherPreset(false)]++;
        weather.state=seed;
        night[weather.WeatherPreset(true)]++;
    }
    for (int count : day) assert(count==1);
    assert(night[0]==1 && night[1]==1 && night[2]==2 && night[3]==0);

    DSGWaveSettings waves;
    assert(waves.Valid() && waves.enable && waves.intervalSeconds==30);
    assert(waves.minWave==4 && waves.maxWave==16 && waves.maxActive==32);
    int alive=0;
    int expected[]={4,8,12,8,0};
    for (int i=0; i<5; ++i) {
        int spawned=waves.WaveSize(i,alive);
        assert(spawned==expected[i]);
        alive+=spawned;
    }
    assert(waves.WaveSize(5,31)==1 && waves.WaveSize(6,0)==16);
    waves.enable=false;
    assert(waves.Valid() && waves.WaveSize(0,0)==0 && waves.WaveSize(12,0)==0);
    waves.enable=true;
    waves.minWave=1;
    waves.maxWave=7;
    assert(waves.Valid() && waves.WaveSize(0,0)==1);
    assert(waves.WaveSize(1,0)==5 && waves.WaveSize(2,0)==7);
    waves.maxActive=3;
    assert(waves.Valid() && waves.WaveSize(2,1)==2);
    waves.maxActive=0; assert(!waves.Valid());
    waves.maxActive=129; assert(!waves.Valid());
    waves.maxActive=32;
    waves.minWave=0; assert(!waves.Valid());
    waves.minWave=8; assert(!waves.Valid());
    waves.maxWave=65; assert(!waves.Valid());
    waves.maxWave=8; assert(waves.Valid() && waves.WaveSize(10,0)==8);
    waves.intervalSeconds=0; assert(!waves.Valid());
    waves.intervalSeconds=601; assert(!waves.Valid());
    for (int delay=0; delay<=600; ++delay) {
        DSGClock clock;
        clock.attackDelaySeconds=delay;
        clock.Tick(0,2,0,100,900000,50);
        clock.Tick(100,2,0,100,900000,50);
        assert(clock.start==100+delay*1000 && clock.until==clock.start+900000);
        DSGLife human;
        assert(!human.CanSpawn(clock.start-1,clock.start) && human.CanSpawn(clock.start,clock.start));
        assert(clock.NextAIWave(clock.start+7100,3000)==clock.start+9000);
    }

    DSGLife scorer;
    scorer.CreditKill(false,true); // Staging.
    scorer.Assign(true);
    scorer.CreditKill(false,true); // Friendly fire.
    assert(scorer.aiKills==0 && scorer.playerKills==0);
    scorer.CreditKill(true,false);
    scorer.CreditKill(true,false);
    scorer.CreditKill(false,false);
    assert(scorer.aiKills==2 && scorer.playerKills==1);
    scorer.Lose();
    scorer.CreditKill(false,true);
    scorer.Assign(false); // Same UID after conversion.
    scorer.CreditKill(true,false);
    scorer.CreditKill(false,false);
    assert(scorer.aiKills==2 && scorer.playerKills==1);
    scorer.CreditKill(false,true);
    assert(scorer.aiKills==2 && scorer.playerKills==2);
    DSGLife nextRound;
    assert(nextRound.aiKills==0 && nextRound.playerKills==0);

    DSGClock breach;
    breach.breach=true;
    breach.attackDelaySeconds=0;
    breach.minimumPlayers=2;
    for (int n=2; n<=32; ++n)
        assert(breach.DefenceSize(n)==n/2);
    breach.Tick(0,1,0,10,60000,20);
    assert(!breach.phase);
    breach.Tick(1,3,0,10,60000,20);
    breach.Tick(11,3,0,10,60000,20);
    assert(breach.phase==2 && breach.start==11 && breach.until==60011);
    DSGClock lost=breach, won=breach, tooLate=breach, empty=breach;
    lost.Tick(12,3,1,10,60000,20,0);
    won.Tick(12,3,0,10,60000,20,2);
    empty.Tick(12,0,0,10,60000,20,0);
    assert(lost.outcome==2 && won.outcome==1 && empty.outcome==3);
    tooLate.Secure(45012,true);
    tooLate.Tick(60013,3,1,10,60000,20,2);
    assert(tooLate.outcome==2);
    breach.Secure(200,true);
    breach.Secure(1100,true);
    assert(breach.captureAt==15200);
    breach.Secure(15000,false);
    assert(!breach.captureAt);
    breach.Secure(45011,true);
    breach.Tick(60010,3,1,10,60000,20,2);
    assert(breach.phase==2);
    breach.Tick(60011,3,1,10,60000,20,2);
    assert(breach.outcome==1);
    breach.Tick(60031,3,0,10,60000,20);
    breach.Tick(60032,3,0,10,60000,20);
    assert(!breach.phase && !breach.captureAt);

    DSGClock town;
    town.town=true;
    town.minimumPlayers=2;
    town.attackDelaySeconds=120;
    for (int n=2; n<=32; ++n)
        assert(town.DefenceSize(n)==n/2 && n-town.DefenceSize(n)==(n+1)/2);
    auto townTick=[&](int now,int alive){ town.Tick(now,5,alive,10,900000,50); };
    town.Tick(0,1,0,10,900000,50);
    assert(town.phase==0);
    townTick(0,0); townTick(10,0);
    assert(town.start==120010 && town.until==1020010);
    assert(!town.ChangeFlag(town.start-1,true,120));
    assert(!town.ChangeFlag(town.start,false,120));
    assert(town.ChangeFlag(town.start,true,120));
    assert(!town.ChangeFlag(town.start+100,true,120));
    assert(town.captureAt==240010);
    assert(town.ChangeFlag(240009,false,120) && !town.captureAt);
    townTick(240010,2);
    assert(town.phase==2);
    DSGClock wiped=town, timeout=town;
    assert(wiped.ChangeFlag(250000,true,120));
    wiped.Tick(250001,4,0,10,900000,50);
    assert(wiped.outcome==2);
    assert(!timeout.ChangeFlag(timeout.until,true,120));
    timeout.Tick(timeout.until,4,2,10,900000,50);
    assert(timeout.outcome==2);
    assert(town.ChangeFlag(1000000,true,120));
    DSGClock lowered=town, strict=town;
    strict.overtime=false;
    strict.Tick(1120000,4,2,10,900000,50);
    assert(strict.outcome==2);
    lowered.Tick(1020010,4,2,10,900000,50);
    assert(lowered.phase==2 && lowered.ChangeFlag(1020011,false,120));
    assert(!lowered.ChangeFlag(1020012,true,120));
    lowered.Tick(1020012,4,2,10,900000,50);
    assert(lowered.outcome==2);
    townTick(1119999,1);
    assert(town.phase==2 && !town.ChangeFlag(1120000,false,120));
    townTick(1120000,1);
    assert(town.outcome==1);
    townTick(1120050,1); townTick(1120060,1);
    assert(!town.captureAt && !town.phase && !town.outcome);

    DSGLife seal;
    seal.Assign(false);
    seal.Lose(true,100,30000);
    assert(seal.defender && !seal.deployed && !seal.CanSpawn(30099,10));
    seal.Lose(true,3000,30000); // Body replaced while waiting.
    assert(seal.CanSpawn(30100,10));
    seal.Assign(true);
    seal.Lose(true,40000,30000);
    assert(seal.defender && !seal.CanSpawn(69999,10) && seal.CanSpawn(70000,10));

    DSGClock rotation;
    for (int i=0; i<33; ++i) {
        int now=30100*i;
        rotation.Tick(now,1,0,1,5,1);
        rotation.Tick(now+1,0,0,1,5,1); // Cancelled countdown.
        assert(rotation.roundNumber==i);
        rotation.Tick(now+2,1,0,1,5,1);
        rotation.Tick(now+3,1,0,1,5,1);
        assert(rotation.start==now+30003 && rotation.until==now+30008);
        rotation.Tick(now+30008,1,i%2,1,5,1);
        rotation.Tick(now+30009,1,0,1,5,1);
        assert(rotation.phase==4 && rotation.roundNumber==i+1);
        rotation.Tick(now+30010,1,0,1,5,1);
    }
    DSGClock solo;
    assert(!solo.ConfigureTeams(0,50));
    assert(!solo.ConfigureTeams(33,50));
    assert(!solo.ConfigureTeams(4,-1));
    assert(!solo.ConfigureTeams(4,101));
    assert(solo.minimumDefenders==4);
    for (int minimum=1; minimum<=32; ++minimum) {
        for (int percent=0; percent<=100; ++percent) {
            assert(solo.ConfigureTeams(minimum,percent));
            for (int n=1; n<=32; ++n) {
                int d=solo.DefenceSize(n);
                assert(d>=1 && d<=n);
                int target=(n>minimum ? n-minimum : 0)*percent;
                assert((n-d)*100>=target && (n-d-1)*100<target);
            }
        }
    }
    assert(solo.ConfigureTeams(4,50));
    for (int n=1; n<=4; ++n) assert(solo.DefenceSize(n)==n);
    assert(solo.DefenceSize(5)==4);
    assert(solo.DefenceSize(6)==5);
    assert(solo.DefenceSize(32)==18);
    solo.Tick(0,1,0,100,1000,50); assert(solo.phase==1);
    solo.Tick(1,0,0,100,1000,50); assert(solo.phase==0);
    solo.Tick(10,1,0,100,1000,50);
    solo.Tick(110,1,0,100,1000,50); assert(solo.phase==2);
    solo.Tick(111,1,0,100,1000,50); assert(solo.outcome==1);
    DSGClock c;
    assert(c.DefenceSize(0)==0);
    for (int n=1; n<=32; ++n) {
        int defenders=c.DefenceSize(n);
        assert(defenders==(n<=4 ? n : 4+(n-4)/2));
        DSGClock round;
        round.Tick(0,n,0,100,1000,50);
        round.Tick(100,n,0,100,1000,50);
        round.Tick(101,n,defenders,100,1000,50);
        assert(round.phase==2 && !round.outcome);
    }
    auto tick=[&](int t, int online, int d){ c.Tick(t,online,d,100,1000,50); };
    tick(0,0,0); assert(c.phase==0);
    tick(1,3,0); assert(c.phase==1);
    tick(98,1,0); assert(c.phase==1 && c.until==101);
    tick(99,0,0); assert(c.phase==0);
    tick(110,6,0); tick(210,6,0);
    assert(c.phase==2 && c.roundNumber==1 && c.start==30210 && c.until==31210);
    assert(c.NextAIWave(215,100)==30210);
    assert(c.NextAIWave(30210,100)==30310);
    DSGLife attacker;
    assert(!attacker.CanSpawn(30209,c.start) && attacker.CanSpawn(30210,c.start));
    attacker.Assign(false);
    assert(!attacker.CanSpawn(30211,c.start));
    attacker.Lose();
    assert(attacker.CanSpawn(30212,c.start));
    DSGLife life;
    life.Assign(true);
    assert(life.defender && life.deployed);
    life.Lose();
    life.Lose(); // Death and body replacement can both report the loss.
    assert(!life.defender && life.CanSpawn(30215,c.start));
    life.Assign(false);
    assert(!life.defender && !life.CanSpawn(30216,c.start));
    DSGLife late;
    assert(late.CanSpawn(30217,c.start));
    assert(c.NextAIWave(30217,100)==30310);
    tick(31209,1,1); assert(c.phase==2);
    tick(31210,4,0); assert(c.phase==3 && c.outcome==1);
    tick(31230,3,1); assert(c.outcome==1);
    tick(31260,3,0); assert(c.phase==4);
    tick(31261,3,0); assert(c.phase==0 && !c.outcome && !c.until);
    tick(31300,6,0); tick(31400,6,0); tick(62400,5,1);
    assert(c.roundNumber==2 && c.phase==3 && c.outcome==2);
    tick(62450,5,0); tick(62451,0,0); tick(62452,0,0);
    assert(c.phase==0 && !c.outcome);
    DSGDraw a,b;
    for (int i=0; i<10000; ++i) {
        int r=a.Next(100);
        assert(r>=0 && r<100 && r==b.Next(100));
        if (!i) assert(r==7);
    }
    std::puts("Shared integer rules passed: teams, phases, waves, respawns, conversion, flag holds, overtime, reset and seeded draws");
}
