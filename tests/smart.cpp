#include <initializer_list>
// Simulate query rates and CSV intervals.
#include "core/logbook.h"
#include "s3/guard.h"
#include <cassert>
#include <cstdio>
using namespace dpf;
void simulate(unsigned step,Focus f){
    Monitor m;
    m.changeProfile(Profile::Dpf);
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
    assert(bool(hit[index(Cmd::Load)])==(f==Focus::Engine));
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
    struct CardMock {
        bool exists(const char* path){return !strcmp(path,"/DPF/REG_00000002.csv");}
    } cardMock;
    unsigned serial=0;
    char fileName[panel::logPathSize];
    assert(panel::nextLog(cardMock,fileName,sizeof fileName,"DPF",serial));
    assert(!strcmp(fileName,"/DPF/DPF_00000001.csv"));
    assert(panel::nextLog(cardMock,fileName,sizeof fileName,"REG",serial));
    assert(!strcmp(fileName,"/DPF/REG_00000003.csv"));
    serial=panel::maxLogNumber;
    assert(!panel::nextLog(cardMock,fileName,sizeof fileName,"ECU",serial) && !fileName[0]);
    panel::GapNotice notice;
    assert(!notice.afterWrite(50,false,0));
    assert(notice.afterWrite(100,true,0) && notice.active(10099));
    assert(!notice.active(10100));
    assert(notice.afterWrite(10200,false,2));
    assert(!notice.afterWrite(20200,false,2));
    assert(notice.afterWrite(0xfffffffeu,false,3) && !notice.active(10000));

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
    assert(panel::logFilename("DTC_123456AB.csv"));
    assert(!panel::logFilename("DTC_../23456.csv"));
    assert(panel::logFilename("TRP_12345678.csv") && panel::logFilename("REG_ABCD1234.csv"));
    assert(panel::logFilename("ECU_12345678.csv") && !panel::logFilename("REG_../12345.csv"));
    struct Card {
        bool present=false, directory=false, writable=true;
        bool exists(const char* path){assert(!strcmp(path,"/DPF"));return present;}
        bool mkdir(const char*){assert(!present);return directory=present=writable;}
        Card open(const char*){return *this;}
        operator bool() const {return present;}
        bool isDirectory() const {return directory;}
    } card;
    assert(panel::ensureLogDir(card) && panel::ensureLogDir(card));
    card.directory=false;
    assert(!panel::ensureLogDir(card));
    card.present=card.writable=false;
    assert(!panel::ensureLogDir(card));
    for(auto prefix:{"TRP","REG","ECU","DPF","DTC"}){
        char path[panel::logPathSize]{};
        assert(snprintf(path,sizeof path,"%s/%s_%08lX.csv",panel::logDir,prefix,42UL)==21);
        assert(panel::logDownload(path+1,20) && panel::logDownload(path+5,16));
        assert(!panel::logDownload(path+1,19));
    }
    assert(!panel::logDownload("XYZ/TRP_12345678.csv",20));
    assert(!panel::logDownload("DPF/../TRP_12345678.csv",23));
    assert(!panel::logDownload("DPF/DTC_LAST.csv",16));
    puts("PASS smart logging and SD folder");
}
