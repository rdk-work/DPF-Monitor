// Symulacja tempa zapytań i częstotliwości zapisu CSV.
#include "core/logbook.h"
#include "s3/guard.h"
#include <cassert>
#include <cstdio>
using namespace dpf;
void simulate(unsigned step,Focus f){
    Monitor m;
    m.changeProfile(Profile::Cffb);
    m.fast=m.elmReady=true;
    m.focus=f;
    m.data.set(Metric::Rpm,820,0);
    m.data.set(Metric::Coolant,80,0);
    assert(m.startStream(0));
    unsigned rpm=0,hit[index(Cmd::None)]{},prev=0,worst=0;
    for(unsigned t=step;t<=180000;t+=step){
        Cmd c=m.next(t);
        assert(c!=Cmd::None && allowed(c,m.profile,true,m.obdReady(t)));
        hit[index(c)]++;
        if(c==Cmd::Rpm){
            if(t-prev>worst) worst=t-prev;
            prev=t;rpm++;
        }
        Result r{Status::Ok};
        if(c==Cmd::Support80){r.payloadSize=4;r.payload[1]=0x20;}
        if(c==Cmd::Status8B){r.payloadSize=7;r.payload[0]=1;}
        if(c==Cmd::Calc114F) r.value=1851;
        m.accept(c,r,t);
    }
    printf("step %u focus %u RPM avg %u ms max %u ms, inlet %u, ash %u, status %u\n",step,unsigned(f),180000/rpm,worst,hit[index(Cmd::Inlet)],hit[index(Cmd::OilAsh)],hit[index(Cmd::Status8B)]);
    assert(hit[index(Cmd::OilAsh)]>=2);
    assert(worst<=step*3+1200 && m.rate10>0);
    assert(hit[index(Cmd::Support80)]==1 && hit[index(Cmd::Status8B)]>0);
    assert(!hit[index(Cmd::Calc2609)] && !hit[index(Cmd::Meas1ABE)]);
    Snapshot h,s;
    assert(h.format(nullptr,0) && s.format(&m,180000));
    assert(strstr(h.line,";010C;0105;22114F;") && strstr(s.line,";18.51;"));
    m.accept(Cmd::DeltaP,{Status::CanError},180000);
    assert(m.spacing==200 && m.next(180100)==Cmd::None);
}
int main(){
    simulate(100,Focus::Engine);simulate(200,Focus::Dashboard);simulate(500,Focus::Inject);
    Cadence c;
    assert(c.due(0,Alert::Normal,false,50));
    assert(!c.due(14999,Alert::Normal,false,50));
    assert(c.due(15000,Alert::Normal,false,50));
    assert(c.due(20000,Alert::Normal,false,80));
    assert(c.due(20100,Alert::Warm,false,80));
    assert(!c.due(21099,Alert::Warm,false,80));
    assert(c.due(21100,Alert::Warm,false,80));
    assert(c.due(21200,Alert::Normal,false,10) && c.tail);
    assert(c.due(26200,Alert::Normal,false,10));
    assert(c.due(321200,Alert::Normal,false,10) && !c.tail);
    assert(panel::logFilename("TRP_12345678.csv") && panel::logFilename("REG_ABCD1234.csv"));
    assert(panel::logFilename("ECU_12345678.csv") && !panel::logFilename("REG_../12345.csv"));
    puts("PASS smart logging");
}
