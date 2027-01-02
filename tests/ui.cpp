// Test the 240 by 320 display and touch gestures.
// Synthetic 240x320 framebuffer and touch events. No hardware required.
#include "s3/screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
using namespace ui;
using namespace dpf;
static unsigned checks;
#define CHECK(test) do { ++checks; if (!(test)) { printf("FAIL %d: %s\n",__LINE__,#test); exit(1); } } while (0)
static uint16_t frame[320*240+2];
static uint32_t t=10;
static View v;
static Screen screen;
static void capture(const char* name) {
    frame[0]=frame[320*240+1]=0x1234;
    screen.draw(frame+1,v,t);
    CHECK(frame[0]==0x1234 && frame[320*240+1]==0x1234);
    static uint16_t tiles[320*240+2];
    tiles[0]=tiles[320*240+1]=0x5678;
    for(int y=0;y<320;y+=40) screen.draw(tiles+1+y*240,v,t,y,y+40);
    CHECK(tiles[0]==0x5678 && tiles[320*240+1]==0x5678);
    CHECK(memcmp(frame+1,tiles+1,320*240*2)==0);
    if (!name) return;
    char path[80];
    snprintf(path,sizeof path,".pio/%s.bmp",name);
    auto* out=fopen(path,"wb");
    CHECK(out);
    auto write=[out](unsigned n, unsigned bytes) {
        while (bytes--) { fputc(n&255,out); n>>=8; }
    };
    write(0x4D42,2); write(54+320*240*3,4); write(0,4); write(54,4);
    write(40,4); write(240,4); write(320,4); write(1,2); write(24,2);
    for (int i=0;i<6;++i) write(0,4);
    for (int y=319;y>=0;--y) for (int x=0;x<240;++x) {
        auto p=frame[1+y*240+x];
        write((p&31)<<3,1); write(((p>>5)&63)<<2,1); write((p>>11)<<3,1);
    }
    fclose(out);
}
static Event tap(int x,int y,int dx=0,int duration=80) {
    screen.input(v,true,{x,y},t);
    auto a=screen.input(v,true,{x+dx,y},t+=duration);
    auto b=screen.input(v,false,{},t+=80);
    return a.action==Action::None?b:a;
}
int main() {
    CHECK(board::width==240 && board::height==320);
    char shot[28];
    for(int i=0;i<56;i++){
        t=i*55;
        snprintf(shot,sizeof shot,"anim%03d",i);
        capture(shot);
    }
    t=2100;capture("ws-start");tap(110,100);CHECK(screen.page==Page::Main);
    capture("ws-off");tap(150,160);CHECK(screen.page==Page::Menu);capture("ws-menu");
    tap(120,295);CHECK(!screen.english && screen.page==Page::Menu);
    for(int pass=0;pass<2;pass++){
        CHECK(screen.english==bool(pass));
        capture(pass?"en-menu":"ws-menu");
        for(unsigned i=0;i<7;i++){
            tap(i%2?175:55,60+46*(i/2));
            CHECK(unsigned(screen.page)==unsigned(Page::Details)+i);capture(nullptr);
            tap(198,295);CHECK(screen.page==Page::Menu);
        }
        tap(175,195);CHECK(screen.page==Page::Settings);
        capture(pass?"en-settings":"ws-settings");
        tap(110,225);CHECK(screen.page==Page::DemoAsk);capture(nullptr);
        tap(198,295);tap(175,195);
        tap(110,165);CHECK(!screen.alertBg);tap(110,165);CHECK(screen.alertBg);
        CHECK(tap(120,65).action==Action::None && screen.english!=bool(pass));
        CHECK(screen.page==Page::Settings && !screen.wifiRequest);
        tap(198,295);
    }
    tap(60,162);CHECK(screen.page==Page::Raw);tap(110,291);CHECK(screen.index==1);
    tap(30,293);v.link=Link::Choose;v.count=2;v.generation=42;
    tap(100,111);CHECK(screen.page==Page::Adapters);
    auto e=tap(90,102);CHECK(e.action==Action::Select && e.selection==1 && e.generation==42);
    v.link=Link::Paused;CHECK(tap(40,40).action==Action::Resume);
    v.link=Link::Connected;
    auto& m=v.monitor;
    m.elmReady=true;m.streaming=true;
    m.data.set(Metric::Rpm,954,t);m.data.set(Metric::Coolant,73,t);
    m.profile=Profile::Dpf;
    screen.open(Page::Menu);
    tap(100,245); CHECK(screen.page==Page::Faults);
    capture("fault-start");
    CHECK(tap(120,248).action==Action::ReadDtc);
    v.scanning=true;CHECK(tap(120,248).action==Action::None);
    v.scanning=false;v.scannedAt=t;v.reportId=1;
    v.faults[0]={Status::Ok,4,{0x2002,0x2453,0x0401,0x1234}};
    v.faults[0].source[1]=8;
    v.faults[1].status=Status::NoData;
    capture("fault-summary");
    tap(100,77);CHECK(screen.faultTab==0);capture("fault-list");
    tap(100,136);CHECK(screen.detail==1);capture("fault-info");
    tap(180,245); CHECK(!screen.confirmation);
    screen.archived=1;
    tap(180,245); CHECK(screen.confirmation==1);capture("fault-confirm");
    CHECK(tap(180,245).action==Action::None && !screen.confirmation);
    tap(180,245); CHECK(tap(45,245).action==Action::ClearDtc);
    tap(100,77);tap(120,291);CHECK(screen.index==1);
    tap(100,100);CHECK(screen.detail==3);capture("fault-unknown");
    tap(50,245);tap(50,245);tap(100,106);CHECK(screen.faultTab==1);
    capture("fault-failed");
    screen.english=true;v.faults[1].status=Status::Ok;capture("fault-empty");
    screen.english=false;tap(30,290);CHECK(screen.page==Page::Main);
    auto put=[&](Cmd cmd,int n){
        auto& sample=m.trials[slotOf(cmd)];sample.cmd=cmd;sample.result.status=Status::Ok;
        sample.result.value=n;sample.when=t;
    };
    put(Cmd::Inlet,316);put(Cmd::Calc114F,1851);put(Cmd::RegenKm,386);put(Cmd::Post2,0);
    screen.rows=567;screen.sd="SD OK";screen.lastWrite=t;strcpy(screen.path,"/DPF/TRP_01234567.csv");
    CHECK(m.percent(t)==86 && m.alert(t)==Alert::Near);
    put(Cmd::Oil,89);put(Cmd::Intake,28);put(Cmd::Map,221);put(Cmd::Baro,97);put(Cmd::Load,64);
    put(Cmd::Battery,1410);put(Cmd::DeltaP,14);
    screen.sd="CSV OFF";screen.rows=0;screen.path[0]=0;
    put(Cmd::Calc114F,1978);CHECK(m.percent(t)==92 && m.alert(t)==Alert::Near);
    capture("ws-near");
    put(Cmd::Calc114F,688);put(Cmd::Inlet,285);
    capture("ws-normal");
    screen.english=true;capture("en-normal");screen.english=false;
    for(int i=1;i<=6;i++){
        tap(194,124,-128);CHECK(screen.page==(i==6?Page::Main:Page(unsigned(Page::Details)+i-1)));
        capture(screen.page==Page::Engine?"ws-engine27":screen.page==Page::Details?"ws-dpf27":nullptr);
    }
    tap(42,122,110);CHECK(screen.page==Page::Raw);
    tap(172,122,-110);CHECK(screen.page==Page::Main);
    put(Cmd::Calc114F,2107);put(Cmd::Post2,10);m.episode.running=true;capture("ws-warm");
    put(Cmd::Calc114F,2107);put(Cmd::DeltaP,32);
    m.temp.active=true;put(Cmd::Inlet,615);CHECK(m.percent(t)==98 && m.alert(t)==Alert::Burn);capture("ws-burn");
    screen.english=true;capture("en-burn");screen.english=false;
    for(int i=0;i<24;i++){
        snprintf(shot,sizeof shot,"anim%03d",56+i);
        capture(shot);t+=140;
    }
    tap(15,295);capture("ws-log");CHECK(tap(110,244).action==Action::Cancel);
    tap(190,295);tap(190,195);tap(110,115);CHECK(screen.page==Page::WifiAsk && !screen.wifiRequest);
    tap(115,220);CHECK(screen.wifiRequest);
    for(unsigned p=0;p<=unsigned(Page::DemoAsk);++p){screen.open(Page(p));capture(nullptr);}
    screen.open(Page::Wifi);
    screen.apName="DPF-TEST";screen.password="12345678";screen.status="Panel na postoju";
    capture("ws-panel15");
    screen.open(Page::Main);t+=26000;CHECK(m.percent(t)==-1);capture(nullptr);
    printf("PASS: %u portrait and touch checks\n",checks);
}