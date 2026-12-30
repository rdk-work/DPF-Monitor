// Testy sygnałów regeneracji i odtwarzanie przebiegu jazdy.
// Synthetic transport outcomes. Optional replay of local CSVs is separate.
#include "core/session.h"
#include "core/history.h"
#include "adv/guard.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
using namespace dpf;

static void start(Monitor& m,uint32_t t) {
    m.changeProfile(Profile::Cffb);
    m.elmReady=true;
    m.data.set(Metric::Rpm,820,t);
    m.data.set(Metric::Coolant,73,t);
    assert(m.startStream(t));
}
static void synthetic() {
    assert(panel::logFilename("DPF_0123abcd.csv"));
    assert(!panel::logFilename("DPF_../aabcd.csv"));
    assert(!panel::logFilename("/DPF_0123abcd.csv"));
    assert(!panel::logFilename("DPF_0123abcd.bin"));
    uint8_t bytes[24]={};
    assert(!panel::headerOK(bytes,24));
    bytes[0]=0xe9; bytes[3]=0x30; bytes[12]=9; bytes[23]=1;
    assert(panel::headerOK(bytes,24));
    assert(!panel::headerOK(bytes,23));
    bytes[12]=0;
    assert(!panel::headerOK(bytes,24));
    for(unsigned n=1;n<sizeof(panel::marker)-1;++n) {
        panel::MarkerCheck scan;
        auto p=reinterpret_cast<const uint8_t*>(panel::marker);
        assert(!scan.add(p,n));
        assert(scan.add(p+n,sizeof(panel::marker)-1-n));
    }
    {
        Monitor m;
        uint32_t t=500;
        start(m,t);
        unsigned hits[didCount]{};
        for(int i=0;i<600;++i) {
            Cmd cmd=m.next(t+=510);
            assert(cmd!=Cmd::None);
            Result r{Status::Ok};
            if (cmd==Cmd::Support80) r=parse(cmd,"7E806418000200000");
            if (cmd==Cmd::Status8B || cmd==Cmd::Baro) r={Status::Negative,0x31};
            if (probe(cmd)) ++hits[slotOf(cmd)];
            m.accept(cmd,r,t);
            assert(m.next(t+509)==Cmd::None);
        }
        assert(hits[slotOf(Cmd::Status8B)]==1 && hits[slotOf(Cmd::Baro)]==1);
        assert(hits[slotOf(Cmd::Post2)]>4*hits[slotOf(Cmd::Battery)]);
        assert(hits[slotOf(Cmd::Map)]>10 && hits[slotOf(Cmd::Inlet)]>40);
    }
    assert(parse(Cmd::Map,"7E80462F40BA0").value==160);
    assert(parse(Cmd::Baro,"7E80462F43364").value==100);
    assert(parse(Cmd::Oil,"7E8056211BE0E2F").value==90);
    assert(parse(Cmd::Intake,"7E80462F40F41").value==25);
    assert(parse(Cmd::Battery,"7E80562105E02C6").value==1420);
    assert(parse(Cmd::Turbo,"7E8056210FB1C40").value==450);
    assert(parse(Cmd::Oil,"7E8056211BEFFFF").status==Status::Range);
    assert(parse(Cmd::Battery,"7E80562105E0000").status==Status::Range);
    assert(parse(Cmd::Map,"7E80462F43364").status==Status::WrongId);
    {
        Settings cfg;
        assert(cfg.valid()); cfg.high=330; assert(!cfg.valid());
        Monitor m; History h;
        uint32_t t=1000;
        start(m,t);
        auto send=[&](Cmd c,int n) {
            Result r{Status::Ok}; r.value=n; r.word=n; m.accept(c,r,t);
        };
        send(Cmd::Inlet,3000); send(Cmd::Calc114F,1851); send(Cmd::RegenKm,390); send(Cmd::Post2,0);
        h.update(m,t); assert(m.percent(t)==86);
        send(Cmd::RegenKm,400); send(Cmd::Calc114F,1901); h.update(m,t);
        assert(h.stats().rate==500 && h.stats().remaining==49);
        for (int i=0;i<22;++i) {
            send(Cmd::Post2,0); send(Cmd::RegenKm,400+i); send(Cmd::Calc114F,2150);
            h.update(m,t);
            send(Cmd::Post2,42); assert(h.update(m,t));
            t+=100; send(Cmd::Calc114F,500); send(Cmd::RegenKm,0);
            assert(h.update(m,t));
        }
        assert(h.book.valid() && h.book.size()==20 && h.stats().completed==20);
        assert(h.book.items[0].id==22 && h.book.items[19].id==3 && h.stats().avgKm==411);
        send(Cmd::RegenKm,11); send(Cmd::Post2,10); assert(h.update(m,t));
        assert(h.book.recover() && h.book.items[0].end==End::Gap);
        assert(h.stats().completed==19);
    }
    assert(beeps(Alert::Normal,Alert::Warm)==2);
    assert(beeps(Alert::Warm,Alert::Burn)==0);
    assert(beeps(Alert::Burn,Alert::Reset)==1);
    assert(beeps(Alert::Reset,Alert::Reset)==0);
    assert(beeps(Alert::Warm,Alert::Missing)==0);
    assert(beeps(Alert::Burn,Alert::Interrupted)==0);
    {
        Monitor m;
        uint32_t t=0xfffff000;
        start(m,t);
        auto send=[&](Cmd c,int n) {
            Result r{Status::Ok}; r.value=n; r.word=n;
            if (c==Cmd::Inlet) r.word=2731+n*10;
            m.accept(c,r,t);
        };
        send(Cmd::RegenKm,445);
        send(Cmd::Calc114F,2137);
        send(Cmd::Inlet,201);
        send(Cmd::Post2,616);
        assert(m.alert(t)==Alert::Warm);
        for (int j=0;j<=5;++j) {
            send(Cmd::Rpm,820); send(Cmd::Coolant,73);
            send(Cmd::RegenKm,445); send(Cmd::Post2,0);
            assert(m.alert(t)==(j==5?Alert::Interrupted:Alert::Warm));
            t+=5000;
        }
        send(Cmd::Post2,10);
        assert(m.alert(t)==Alert::Warm);
        m.accept(Cmd::Post2,{Status::NoData},t);
        assert(m.alert(t)==Alert::Missing);
        send(Cmd::Inlet,500);
        assert(m.alert(t)==Alert::Thermal);
        send(Cmd::Post2,0);
        send(Cmd::Outlet,350);
        send(Cmd::Meas114E,700); send(Cmd::Meas114E,690);
        assert(m.alert(t)==Alert::Passive);
        send(Cmd::Post2,10);
        send(Cmd::RegenKm,0);
        assert(m.alert(t)!=Alert::Reset);
        m.disconnect();
        assert(m.alert(t)==Alert::Missing);
    }
    constexpr Cmd b=Cmd::Status8B;
    assert(advertises8B(parse(Cmd::Support80,"7E806418000200000")));
    assert(!advertises8B(parse(Cmd::Support80,"7E8064180FFdFFFFF")));
    assert(parse(b,"7E81009418B03030000").status==Status::Length);
    assert(parse(b,"7E81009418B03030000\r7E921000000").status==Status::WrongEcu);
    assert(parse(b,"7E81009418B03030000\r7E822000000").status!=Status::Ok);
    assert(parse(b,"7E81009418B03030000\r7E8210000").status==Status::Length);
    assert(parse(b,"7E81009418C03030000\r7E821000000").status==Status::WrongId);
    assert(parse(b,"7E8037F0131").nrc==0x31);
    assert(parse(Cmd::DirectVW,"7E8037F2231").nrc==0x31);
    assert(parse(Cmd::DirectVW,"7E8100A629D63030144\r7E82100010020").payloadSize==7);
    assert(flag8B(parse(b,"7E81009418B02030000\r7E821000000"))==Flag8B::Unsupported);
    assert(flag8B(parse(b,"7E81009418B03020000\r7E821000000"))==Flag8B::Off);
    assert(flag8B(parse(b,"7E81009418B01030000\r7E821000000"))==Flag8B::Running);
    assert(flag8B(parse(b,"7E81009418B03010000\r7E821000000"))==Flag8B::Passive);
    Elm elm;
    assert(elm.start(b,0));
    Result reply;
    for (uint8_t v:"018B\r7E81009418B03030000\r7E82100000055555555>") {
        if (!v) break;
        reply=elm.feed(&v,1,1);
        assert(v=='>' || reply.status==Status::Waiting);
    }
    assert(flag8B(reply)==Flag8B::Active);
    for (int mode=0;mode<3;++mode) {
        Monitor m;
        uint32_t t=0;
        start(m,t);
        unsigned masks=0, flags=0;
        for (int j=0;j<125;++j) {
            Cmd c=m.next(t+=660);
            Result r{Status::Ok};
            if (c==Cmd::Support80) {
                ++masks;
                r=parse(c,mode?"7E806418000200000":"7E806418000000000");
            }
            if (c==b) {
                ++flags;
                r=mode==1?parse(b,"7E81009418B00000000\r7E821000000"):reply;
            }
            m.accept(c,r,t);
        }
        assert(masks==1 && (mode==2?flags>1:flags==unsigned(mode)));
    }
    assert(parse(Cmd::RegenLevel,"7E8 04 62 1A D3 FF").value==255);
    assert(parse(Cmd::RegenLevel,"7E8 05 62 1A D3 00 01").status==Status::Length);
    assert(parse(Cmd::RegenLevel,"7E8 04 62 1A C2 02").status==Status::WrongId);
    assert(parse(Cmd::RegenDuration,"7E8 05 62 1A C0 01 02").value==258);
    assert(parse(Cmd::RegenDuration,"7E8 04 62 1A C0 FF").status==Status::Length);
    assert(parse(Cmd::RegenStats,"7E9 04 62 1A CD 01").status==Status::WrongEcu);
    for (unsigned hot=0;hot<2;hot++) {
        Monitor m;
        uint32_t t=0xfffff000;
        start(m,t);
        unsigned hits[didCount]{};
        uint32_t first=0;
        for (int j=0;j<320;j++) {
            Cmd c=m.next(t+=660);
            assert(c!=Cmd::None);
            Result r{Status::Ok};
            if (uds(c)) {
                unsigned n=++hits[slotOf(c)];
                if (c==Cmd::RegenRaw || c==Cmd::RegenLock)
                    r=parse(c,"7E8 03 7F 22 31");
                if (c==Cmd::Post3) r.value=165;
                if (c==Cmd::Inlet) r.value=hot?480:170;
                if (c==Cmd::Cyl1 && n==1) { first=t; r.status=Status::NoData; }
                if (c==Cmd::Cyl1 && n==2) assert(t-first>=30000);
                if (c==Cmd::RegenStats) r.status=Status::CanError;
                if (c==Cmd::RegenLevel) r=parse(c,"7E8 03 7F 22 22");
            }
            m.accept(c,r,t);
            assert(m.data.regen.get(t)==RegenState::Unknown);
        }
        for (auto c:probes) assert(hits[slotOf(c)]);
        assert(hits[slotOf(Cmd::RegenLock)]==1);
        assert(hits[slotOf(Cmd::RegenRaw)]==1);
        assert(hits[slotOf(Cmd::RegenStats)]==3);
        assert(hits[slotOf(Cmd::RegenLevel)]==3);
        assert(hits[slotOf(Cmd::Cyl1)]>2);
        m.cancelVerification();
        assert(m.startStream(t));
        for (unsigned j=0;j<40;j++) {
            auto c=m.next(t+=660);
            m.accept(c,Result{Status::Ok},t);
        }
        assert(m.trials[slotOf(Cmd::RegenLock)].result.status==Status::Ok);
    }
    puts("PASS: REGEN lengths, IDs, refusal, bounded retries, restart, timer wrap");
}
int main(int argc,char** argv) {
    synthetic();
    unsigned total=0, ok=0, refusals=0, missing=0, can=0;
    for (int i=1;i<argc;i++) {
        FILE* file=fopen(argv[i],"rb");
        char line[512];
        assert(file && fgets(line,sizeof line,file));
        Monitor replay;
        unsigned session=0, warm=0, burn=0, reset=0;
        while (fgets(line,sizeof line,file)) {
            char* col[8]{line};
            for (int j=1;j<8;j++) {
                auto p=strchr(col[j-1],';');
                assert(p);
                *p=0;
                col[j]=p+1;
            }
            Cmd c=Cmd::None;
            for (unsigned j=initCount;j<index(Cmd::None);++j)
                if (!strcmp(command(Cmd(j)),col[3])) c=Cmd(j);
            assert(c!=Cmd::None);
            if (direct(c)) for (auto p=col[4];*p;++p) if (*p=='|') *p='\r';
            auto r=parse(c,col[4]);
            unsigned now=strtoul(col[0],nullptr,10), id=strtoul(col[1],nullptr,10);
            if (id!=session || !replay.streaming) {
                session=id;
                replay.changeProfile(Profile::Cffb);
                replay.elmReady=true;
                replay.streaming=true;
            }
            replay.accept(c,r,now);
            auto state=replay.alert(now);
            if (!warm && state==Alert::Warm) warm=now;
            if (!burn && state==Alert::Burn) burn=now;
            if (!reset && state==Alert::Reset) reset=now;
            char value[80]{};
            outcome(value,sizeof value,Entry{c,r,0});
            if (strcmp(value,col[5]) || strcmp(description(r.status),col[6])) {
                printf("Mismatch %s %s %s\n",col[0],value,col[5]); return 1;
            }
            ++total;
            ok+=r.status==Status::Ok;
            refusals+=r.status==Status::Negative;
            missing+=r.status==Status::NoData;
            can+=r.status==Status::CanError;
        }
        if (warm || burn || reset) printf("Alarm replay ms: warm %u burn %u reset %u\n",warm,burn,reset);
        if (strstr(argv[i],"D49B8969")) assert(warm==13261334 && burn==13406199 && reset==13812699);
        fclose(file);
    }
    if (argc>1) printf("Replayed %u: OK %u, negative %u, NO DATA %u, CAN ERROR %u\n",total,ok,refusals,missing,can);
}
