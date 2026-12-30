// Testy nawigacji klawiaturą i rysowania ekranów.
// Synthetic Cardputer ADV events, frames and display. No device I/O.
#include "adv/ui.h"
#include <stdio.h>
#include <initializer_list>
#include <stdlib.h>
#include <string.h>
using namespace adv;
using namespace dpf;
static unsigned checks;
#define CHECK(test) do { ++checks; if (!(test)) { printf("FAIL %d: %s\n",__LINE__,#test); exit(1); } } while (0)
static Screen screen;
static View view;
static uint32_t t=5000;
static uint16_t frame[width*height+2];
static Event hit(int code) {
    return screen.press(key(uint8_t(0x80 | code)),view,t);
}
static void capture(const char* label) {
    frame[0]=frame[width*height+1]=0x1234;
    screen.draw(frame+1,view,t);
    CHECK(frame[0]==0x1234 && frame[width*height+1]==0x1234);
    if (!label) return;
    char path[80];
    snprintf(path,sizeof path,".pio/adv-%s.bmp",label);
    auto* out=fopen(path,"wb");
    CHECK(out);
    auto write=[out](unsigned n, unsigned bytes) {
        while (bytes--) { fputc(n&255,out); n>>=8; }
    };
    write(0x4D42,2); write(54+width*height*3,4); write(0,4); write(54,4);
    write(40,4); write(width,4); write(height,4); write(1,2); write(24,2);
    for (int i=0;i<6;++i) write(0,4);
    for (int y=height-1;y>=0;--y) for (int x=0;x<width;++x) {
        auto p=frame[1+y*width+x];
        write((p&31)<<3,1); write(((p>>5)&63)<<2,1); write((p>>11)<<3,1);
    }
    fclose(out);
}
int main() {
    for (unsigned i=0;i<128;++i) CHECK(!key(i));
    CHECK(!key(0x80) && !key(0xff));
    CHECK(key(0x91)=='s' && key(0x97)=='d');
    capture("start");
    hit(68);
    CHECK(screen.page==Page::Details);
    hit(54);
    CHECK(screen.page==Page::Main);
    hit(67);
    CHECK(screen.page==Page::Menu);
    capture("menu");
    hit(58);
    hit(67);
    CHECK(screen.page==Page::Adapters);
    view.count=2;
    view.link=Link::Choose;
    view.generation=12;
    view.choices[0]={true,-76,0x821};
    view.choices[1]={false,-43,0x147};
    CHECK(hit(67).action==Action::None);
    capture("ble");
    hit(57);
    auto e=hit(67);
    CHECK(e.action==Action::Select && e.selection==1 && e.generation==12);
    hit(17);
    CHECK(screen.page==Page::Adapters);
    CHECK(hit(44).action==Action::None && screen.page==Page::Forget);
    CHECK(hit(67).action==Action::Scan);
    hit(1);
    CHECK(screen.page==Page::Main);
    hit(26);
    CHECK(screen.page==Page::Trials && hit(67).action==Action::None);
    hit(52);
    CHECK(screen.page==Page::Profile && hit(67).action==Action::ProfileCffb);
    auto& m=view.monitor;
    view.link=Link::Connected;
    m.profile=Profile::Cffb;
    m.elmReady=true;
    m.data.set(Metric::Rpm,1234,t);
    m.data.set(Metric::Coolant,95,t);
    CHECK(hit(42).action==Action::None && screen.page==Page::Info);
    capture("info");
    hit(26);
    CHECK(hit(67).action==Action::Batch);
    CHECK(m.beginVerification(t,true));
    const char* frames[]={
        "7E8 05 62 11 4F 06 40","7E8 05 62 11 4E 02 58",
        "7E8 05 62 11 B2 0F BF","7E8 05 62 10 F9 0D 03",
        "7E8 05 62 14 F5 00 08","7E8 05 62 11 53 00 15",
        "7E8 07 62 11 56 00 05 DC 00","7E8 07 62 11 5E 00 00 A8 C0"
    };
    const int expected[]={1600,600,130,60,8,21,384,720};
    for (unsigned i=0;i<batchSize;++i) {
        Cmd cmd=m.next(t+=700);
        CHECK(cmd==batch[i]);
        auto r=parse(cmd,frames[i]);
        CHECK(r.status==Status::Ok && r.value==expected[i]);
        m.accept(cmd,r,t);
        CHECK(!m.data.get(dids[slotOf(cmd)].metric).valid);
    }
    CHECK(!m.verifying && !uds(m.next(t+=700)));
    CHECK(parse(Cmd::DeltaP,"7E8056214F5FFFE").value==-2);
    CHECK(parse(Cmd::RegenKm,"7E807621156FF000000").status==Status::Range);
    CHECK(parse(Cmd::RegenTime,"7E80562115E0011").status==Status::Length);
    CHECK(parse(Cmd::RegenTime,frames[6]).status==Status::WrongId);
    CHECK(parse(Cmd::Inlet,"7E8056211B209E3").value==-20);
    capture("batch");
    hit(68);
    CHECK(screen.rawPage==1 && hit(67).action==Action::None);
    capture("raw1");
    hit(68);
    CHECK(screen.rawPage==2);
    capture("raw2");
    hit(68);
    CHECK(!screen.rawPage);
    hit(64);
    CHECK(hit(67).action==Action::None);
    m.trials[0]={Cmd::Calc114F,parse(Cmd::Calc114F,"7E8 05 62 11 4F FF 9C 55 55"),t};
    capture("trial");
    CHECK(screen.row==1);
    m.verifying=true;
    CHECK(hit(65).action==Action::Cancel);
    CHECK(hit(53).action==Action::None && screen.page==Page::Log);
    m.verifying=false;
    CHECK(hit(22).action==Action::None);
    m.paused=true;
    CHECK(hit(22).action==Action::Resume);
    CHECK(hit(23).action==Action::Demo);
    m.simulation(true);
    for (int i=0;i<3;i++) m.demoSample(false,t+=500);
    capture("demo");
    hit(68);
    capture("details");
    for (int code:{17,22,26,52,53,42,44}) CHECK(hit(code).action==Action::None);
    hit(67);
    for (int i=0;i<3;i++) m.demoSample(true,t+=500);
    capture("regen");
    CHECK(hit(23).action==Action::Live);
    m.simulation(false);
    CHECK(!m.data.get(Metric::Calculated).valid && m.profile==Profile::Basic);
    for (unsigned i=0;i<=unsigned(Page::Forget);++i) {
        screen.open(Page(i));
        capture(nullptr);
    }
    screen.open(Page::Main);
    hit(position(2,2));
    CHECK(screen.page==Page::Auto && hit(67).action==Action::None);
    m.changeProfile(Profile::Cffb);
    m.elmReady=true;
    m.data.set(Metric::Rpm,820,t);
    m.data.set(Metric::Coolant,82,t);
    CHECK(hit(67).action==Action::Stream && m.startStream(t));
    CHECK(!m.beginVerification(t,true));
    unsigned visits[didCount]{};
    for (unsigned j=0;j<43;++j) {
        Cmd c=m.next(t+=660);
        CHECK(c!=Cmd::None);
        CHECK(m.next(t+10)==Cmd::None);
        Result r{Status::Ok};
        if (c==Cmd::Support80) r=parse(c,"7E806418000200000");
        else if (c==Cmd::Status8B) r=parse(c,"7E81009418B03030000\r7E821000000");
        else if (!uds(c)) r.value=c==Cmd::Rpm?820:82;
        else {
            ++visits[slotOf(c)];
            char f[44];
            auto& d=dids[slotOf(c)];
            snprintf(f,sizeof f,"7E8 05 62 %04X %04X",unsigned(d.number),c==Cmd::Cyl1?0xffe6u:12u);
            if (d.bytes==1) snprintf(f,sizeof f,"7E8 04 62 %04X 0C",unsigned(d.number));
            r=parse(c,f);
            for (unsigned k=0;k<batchSize;++k) if (batch[k]==c) r=parse(c,frames[k]);
            if (c==Cmd::Post2) r=parse(c,"7E80562163B0000");
            if (c==Cmd::RegenRaw) r=parse(c,"7E8 03 7F 22 31");
        }
        m.accept(c,r,t);
    }
    CHECK(visits[slotOf(Cmd::RegenRaw)]==1 && visits[slotOf(Cmd::Calc114F)]>=2);
    CHECK(!visits[1] && !visits[3]);
    CHECK(!m.data.get(Metric::Calculated).valid);
    CHECK(m.trials[slotOf(Cmd::Cyl1)].result.value==-26);
    CHECK(m.data.regen.get(t)==RegenState::Unknown);
    screen.sd="SD OK";
    capture("auto");
    auto inlet=[&](int tenths) {
        char packet[40];
        snprintf(packet,sizeof packet,"7E8 05 62 11 B2 %04X",unsigned(tenths+2731));
        m.accept(Cmd::Inlet,parse(Cmd::Inlet,packet),t);
    };
    m.accept(Cmd::Calc114F,parse(Cmd::Calc114F,"7E80562114F0707"),t);
    inlet(4500);
    CHECK(m.heat(t)==Heat::Normal);
    capture("green");
    m.accept(Cmd::Calc114F,parse(Cmd::Calc114F,"7E80562114F0708"),t);
    CHECK(m.heat(t)==Heat::Near);
    capture("near");
    inlet(2010);
    m.accept(Cmd::Post2,parse(Cmd::Post2,"7E80562163B0268"),t);
    CHECK(m.alert(t)==Alert::Warm);
    screen.open(Page::Injectors);
    capture("warm7");
    CHECK(screen.page==Page::Auto);
    inlet(4501);
    CHECK(m.alert(t)==Alert::Burn);
    capture("burn7");
    CHECK(m.heat(t)==Heat::Hot && m.temp.initialSoot==1800);
    capture("hot");
    inlet(4000);
    CHECK(m.heat(t)==Heat::Hot && m.temp.peak==4501);
    inlet(3999);
    CHECK(m.heat(t)==Heat::Near);
    inlet(4900);
    CHECK(m.heat(t+25000)==Heat::Missing);
    m.accept(Cmd::Inlet,{Status::NoData},t);
    CHECK(m.heat(t)==Heat::Missing && !m.temp.active);
    inlet(5670);
    m.accept(Cmd::Calc114F,parse(Cmd::Calc114F,"7E80562114F0202"),t);
    m.accept(Cmd::RegenKm,parse(Cmd::RegenKm,"7E80762115600000010"),t);
    CHECK(m.alert(t)==Alert::Reset);
    capture("reset7");
    CHECK(screen.press('i',view,t).action==Action::None && screen.page==Page::Info);
    CHECK(screen.press(8,view,t).action==Action::None && screen.page==Page::Auto && m.streaming);
    hit(position(1,2));
    CHECK(screen.page==Page::Injectors);
    capture("inject");
    CHECK(screen.press('m',view,t).action==Action::None && screen.page==Page::Motor);
    m.accept(Cmd::Map,parse(Cmd::Map,"7E80462F40BA0"),t);
    m.accept(Cmd::Baro,parse(Cmd::Baro,"7E80462F43364"),t);
    m.accept(Cmd::Oil,parse(Cmd::Oil,"7E8056211BE0E2F"),t);
    m.accept(Cmd::Intake,parse(Cmd::Intake,"7E80462F40F41"),t);
    m.accept(Cmd::Battery,parse(Cmd::Battery,"7E80562105E02C6"),t);
    m.accept(Cmd::Turbo,parse(Cmd::Turbo,"7E8056210FB1C40"),t);
    capture("motor10");
    screen.history.book.count=1;
    screen.history.book.items[0]={1,551,454,2146,479,631,End::Reset,true};
    screen.history.points=64;
    for(int j=0;j<64;j++) screen.history.graph[j]=j<38?200+j*11:618-(j-38)*12;
    CHECK(hit(position(2,7)).action==Action::None && screen.page==Page::History);
    capture("history10");
    CHECK(hit(position(2,9)).action==Action::None && screen.page==Page::Stats);
    capture("stats10");
    CHECK(hit(position(3,6)).action==Action::None && screen.page==Page::Plot);
    capture("plot10");
    CHECK(hit(position(2,5)).action==Action::None && screen.page==Page::Confirm);
    capture("confirm10");
    screen.open(Page::Wifi);
    screen.apName="DPF-TEST"; screen.password="0000000000000000"; screen.status="Panel na postoju";
    capture("wifi10");
    screen.press('w',view,t);
    hit(68);
    CHECK(screen.page==Page::Signals);
    capture("signal");
    hit(68);
    CHECK(screen.page==Page::RegenTest);
    capture("regen-test");
    hit(68);
    CHECK(screen.page==Page::Direct);
    CHECK(hit(position(1,3)).action==Action::None && screen.page==Page::Direct);
    capture("ecu");
    hit(68);
    CHECK(screen.page==Page::Auto);
    CHECK(hit(position(2,6)).action==Action::None && screen.page==Page::RegenTest);
    CHECK(hit(67).action==Action::Cancel);
    m.cancelVerification();
    CHECK(!m.streaming && !uds(m.next(t+=700)));
    CHECK(m.startStream(t));
    m.disconnect();
    CHECK(!m.streaming && !m.obdReady(t));
    printf("PASS: %u checks, Cardputer ADV synthetic keyboard and rendering\n",checks);
}
