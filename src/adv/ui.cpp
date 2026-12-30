// Render screens and handle keyboard navigation.
#include "ui.h"
#include <string.h>

namespace adv {
using namespace dpf;
namespace {
using Color=uint16_t;
constexpr Color bg=0x0862, panel=0x1146, muted=0xaddb, white=0xffff,
                cyan=0x4f39, amber=0xfd87, ink=0x20c0;
struct Glyph { uint16_t code,offset; uint8_t advance; int8_t x,y; uint8_t w,h; };
#include "../s3/font.inc"
struct Face {
    const Glyph* glyphs;
    const uint8_t* pixels;
    unsigned count;
    const Glyph& next(const char*& p) const {
        unsigned c=uint8_t(*p++);
        if (c>=192) {
            unsigned n=c>=224?2:1;
            c &= n==2 ? 15:31;
            while (n-- && *p) c=c*64+(uint8_t(*p++)&63);
        }
        for (unsigned i=0;i<count;++i) if (glyphs[i].code==c) return glyphs[i];
        return glyphs[0];
    }
    int length(const char* p) const {
        int n=0;
        while (*p) n+=next(p).advance;
        return n;
    }
};
template<size_t N> constexpr Face face(const Glyph (&g)[N],const uint8_t* data) {
    return {g,data,N};
}
constexpr Face small=face(g14,alpha14), regular=face(g18,alpha18), big=face(g68,alpha68);
Color mix(Color a,Color b,int weight) {
    int rest=15-weight;
    return (((a>>11)*rest+(b>>11)*weight)/15<<11) |
        (((a>>5&63)*rest+(b>>5&63)*weight)/15<<5) | (((a&31)*rest+(b&31)*weight)/15);
}
struct Canvas {
    Color* out;
    void box(int x,int y,int w,int h,Color c) {
        for (int j=y;j<y+h;++j) for (int i=x;i<x+w;++i) out[j*width+i]=c;
    }
    // Render the same Polish glyphs as the touch version, fitted to the available field.
    void print(int x,int y,const char* s,Color color=white,Face f=small,
               int end=width,bool alignRight=false,int scale=100) {
        int len=f.length(s);
        if (!len || end<=x) return;
        if (len*scale>(end-x)*100) scale=(end-x)*100/len;
        if (alignRight) x=end-len*scale/100;
        int cursor=0;
        while (*s) {
            const auto& g=f.next(s);
            unsigned offset=g.offset;
            int left=0,alpha=0;
            for (int j=0;j<g.h;++j) for (int i=0;i<g.w;++i) {
                if (!left) {
                    const auto packed=f.pixels[offset++];
                    left=(packed>>4)+1;
                    alpha=packed&15;
                }
                --left;
                const int dx=cursor+g.x+i, dy=g.y+j;
                if (!alpha || (dx+1)*scale/100==dx*scale/100 || (dy+1)*scale/100==dy*scale/100) continue;
                int px=x+dx*scale/100,py=y+dy*scale/100;
                // Fill the whole destination cell when enlarging the alert face.
                const int right=x+(dx+1)*scale/100, bottom=y+(dy+1)*scale/100;
                for (int yy=py;yy<bottom && yy<height;++yy)
                    for (int xx=px;xx<right && xx<end;++xx) {
                        if (xx<0 || yy<0) continue;
                        auto& dest=out[yy*width+xx];
                        dest=alpha==15?color:mix(dest,color,alpha);
                    }
            }
            cursor+=g.advance;
        }
    }
    void right(int y,const char* s,Color color=white,int start=100,Face f=small) {
        print(start,y,s,color,f,234,true);
    }
    void header(const char* s,const View& v) {
        box(0,0,width,21,panel);
        print(6,1,s,white,small,139);
        right(1,v.monitor.demo?"DEMO":linkText(v.link),v.monitor.demo?amber:cyan,140);
    }
    void bottom(const char* s) {
        box(0,115,width,20,panel);
        print(5,116,s,muted,small,236);
    }
    void datum(const Reading& d,Metric m,int y,uint32_t now,Color color,int start,Face f=small) {
        char number[18],full[40];
        valueText(number,sizeof number,d,m,now);
        snprintf(full,sizeof full,"%s %s",number,unit(m));
        right(y,full,color,start,f);
    }
    void dashboard(const View& v,uint32_t now) {
        const auto& m=v.monitor;
        const auto& d=m.data;
        const auto state=d.regen.get(now);
        const bool active=state==RegenState::Active;
        bool lost=state==RegenState::Missing || (!m.demo && !m.obdReady(now));
        bool measuredOnly=!d.get(Metric::Calculated).fresh(now) && d.get(Metric::Measured).fresh(now);
        const Color fg=white;
        if (active) box(0,0,width,height,0x8800);
        const Color stateColor=active?0xf800:(now/4000%3==2?amber:0x07e0);
        header(measuredOnly?"Sadza zmierzona":"Sadza obliczona",v);
        char value[22];
        valueText(value,sizeof value,d,measuredOnly?Metric::Measured:Metric::Calculated,now);
        if (m.demo) {
            const int w=active && (now/900)%2?4:2;
            box(0,20,width,w,stateColor);
            box(0,112,width,w,stateColor);
        }
        print(4,23,value,fg,big,137,false,70);
        print(137,53,"g",fg,regular);
        box(155,28,1,47,active?ink:panel);
        datum(d,Metric::Before,27,now,fg,161,regular);
        datum(d,Metric::Distance,54,now,fg,161,regular);
        if (!active) box(5,84,230,25,panel);
        print(9,87,"Regeneracja",active?white:muted);
        print(104,86,lost?"Brak danych":active?"Wypalanie":
              state==RegenState::Inactive?"Nieaktywna":"Nieznany",
              active?white:lost?white:cyan,regular,230,true);
        bottom(m.demo?"Spacja: szczegóły     D: LIVE":"A: AUTO   Enter: menu   D: DEMO");
    }
    void details(const View& v,uint32_t now) {
        header("Szczegóły DPF",v);
        const char* labels[]={"Zmierzona","Ciśnienie","Przed DPF","Za DPF","Od regeneracji","Popiół"};
        constexpr Metric ids[]={Metric::Measured,Metric::Pressure,Metric::Before,Metric::After,Metric::Minutes,Metric::Ash};
        for (int i=0;i<6;++i) {
            print(7,22+i*18,labels[i],muted);
            datum(v.monitor.data,ids[i],22+i*18,now,white,132);
        }
    }
    void streamValue(const Monitor& m,Cmd cmd,uint32_t now,char* s,size_t cap) {
        const auto& e=m.trials[slotOf(cmd)];
        if (!m.streaming || !m.obdReady(now) || e.cmd!=cmd ||
            (e.result.status==Status::Ok && now-e.when>=35000)) snprintf(s,cap,"—");
        else if (e.result.nrc) snprintf(s,cap,"NRC %02X",unsigned(e.result.nrc));
        else if (cmd==Cmd::Calc114F && e.result.status==Status::Ok) {
            char num[18];
            decimal(num,sizeof num,e.result.value);
            snprintf(s,cap,"%s g",num);
        } else outcome(s,cap,e);
    }
    void warning(const Monitor& m,uint32_t now,const char* sd,Alert a) {
        const unsigned phase=(now/125)%16;
        box(0,0,width,height,mix(0x7000,0xc800,phase<8?phase*2:30-phase*2));
        print(5,2,"UWAGA DPF",white);
        right(2,sd,white);
        print(6,25,a==Alert::Warm?"ROZGRZEWANIE ?":a==Alert::Burn?"WYPALANIE ?":"WYSOKA TEMP. ?",white,regular,235,false,144);
        char s[44];
        streamValue(m,Cmd::Inlet,now,s,sizeof s);
        print(6,63,s,white,regular,112,false,125);
        streamValue(m,Cmd::Calc114F,now,s,sizeof s);
        print(118,63,s,white,regular,234,true,125);
        uint32_t secs=(now-(a==Alert::Thermal?m.temp.start:m.episode.since))/1000;
        snprintf(s,sizeof s,"Czas %02lu:%02lu",static_cast<unsigned long>(secs/60),static_cast<unsigned long>(secs%60));
        print(6,94,s,white);
        streamValue(m,Cmd::RegenKm,now,s,sizeof s);
        right(94,s,white,134);
        bottom("Szacunek   Spacja: dane");
    }
    void summary(const Monitor& m,unsigned rawPage,uint32_t now,const char* sd=nullptr) {
        char s[80];
        unsigned count=0;
        for (auto cmd:batch) if (m.trials[slotOf(cmd)].cmd==cmd) ++count;
        box(0,0,width,20,panel);
        if (sd) {
            const auto state=m.alert(now);
            const Color tint=state==Alert::Near?0x9240:state==Alert::Normal || state==Alert::Reset?0x0345:
                state==Alert::Passive?0x0255:state==Alert::Interrupted?0x9b60:0x3186;
            box(0,0,width,114,tint);
            snprintf(s,sizeof s,"%s",state==Alert::Passive?"Pasywna ?":
                state==Alert::Interrupted?"Przerwane ?":state==Alert::Reset?"Reset km":
                state==Alert::Near?"Sadza >= 18 g":
                state==Alert::Normal?"DPF < 18 g":m.streaming?"Brak danych":"DPF CFFB");
        }
        else if (rawPage) snprintf(s,sizeof s,"TEST RAW %u/2",rawPage);
        else snprintf(s,sizeof s,"TEST DPF %u/%u",count,batchSize);
        if (sd && m.percent(now)>=0 && (m.alert(now)==Alert::Normal || m.alert(now)==Alert::Near)) {
            snprintf(s,sizeof s,"DPF ~%d%%  %s",m.percent(now),m.alert(now)==Alert::Near?"Blisko?":"");
            box(0,111,m.percent(now)*width/100,3,white);
        }
        print(4,1,s,sd?white:amber);
        if (sd) right(1,sd,cyan,142);
        else if (m.extendedBatch) {
            snprintf(s,sizeof s,"Start %lu s",static_cast<unsigned long>(m.batchStart/1000));
            right(1,s,cyan,127);
        } else right(1,"CFFB",cyan);
        if (rawPage) {
            for (unsigned j=0;j<4;++j) {
                unsigned i=4*(rawPage-1)+j;
                auto cmd=batch[i];
                const auto& e=m.trials[slotOf(cmd)];
                int y=23+int(j)*22;
                print(4,y,command(cmd)+2,cyan);
                if (e.cmd==Cmd::None) snprintf(s,sizeof s,"—");
                else if (*e.result.raw) snprintf(s,sizeof s,"%s",e.result.raw);
                else outcome(s,sizeof s,e);
                print(48,y,s,white,small,236);
            }
        } else {
            const char* labels[]={"Obl.","Zm.","Przed","Za","Ciśn.","Popiół","Od","Czas","RPM","Płyn"};
            box(119,21,1,92,panel);
            for (unsigned i=0;i<10;++i) {
                const int x=(i%2)*120, y=21+(i/2)*18;
                print(x+3,y,labels[i],sd?white:muted,small,x+45);
                Color color=white;
                if (i<batchSize) {
                    const auto cmd=batch[i];
                    const auto& e=m.trials[slotOf(cmd)];
                    if (sd && cmd==Cmd::Inlet && m.validTrial(cmd,now) && e.result.word>=2731) {
                        int tenths=int(e.result.word)-2731;
                        snprintf(s,sizeof s,"%d,%d °C",tenths/10,tenths%10);
                    } else if (sd) streamValue(m,cmd,now,s,sizeof s);
                    else if (e.cmd!=cmd) snprintf(s,sizeof s,"—");
                    else if (e.result.status!=Status::Ok) {
                        color=amber;
                        if (e.result.nrc) snprintf(s,sizeof s,"NRC %02X",unsigned(e.result.nrc));
                        else outcome(s,sizeof s,e);
                    } else if (cmd==Cmd::Calc114F) {
                        char value[16];
                        decimal(value,sizeof value,e.result.value);
                        snprintf(s,sizeof s,"%s g",value);
                    } else outcome(s,sizeof s,e);
                } else {
                    color=cyan;
                    const auto& sample=sd?m.data.get(i==8?Metric::Rpm:Metric::Coolant):
                        (i==8?m.batchRpm:m.batchCoolant);
                    if (sd?sample.fresh(now):(m.extendedBatch && sample.valid))
                        snprintf(s,sizeof s,"%ld%s",long(sample.value),i==8?"":" °C");
                    else snprintf(s,sizeof s,"—");
                }
                print(x+45,y,s,color,small,x+116,true);
            }
        }
    }
    void history(const View& v,bool trials,unsigned row,uint32_t now,unsigned rawPage) {
        const auto& m=v.monitor;
        if (trials && (!row || rawPage)) {
            summary(m,rawPage,now);
            if (m.verifying) bottom("Odczyt...     Back: przerwij");
            else if (m.profile!=Profile::Cffb) bottom("P: wybierz profil CFFB");
            else if (rawPage) bottom("Spacja: dalej     T: wyniki");
            else if (!m.obdReady(now)) bottom("Brak OBD     Spacja: RAW");
            else bottom("Enter: start   Spacja: RAW   /: DID");
            return;
        }
        if (trials) --row;
        const auto& e=trials?m.trials[slotOf(batch[row])]:m.logs[row];
        char s[80];
        snprintf(s,sizeof s,"%s %u/%u",trials?"Próba DPF":"Dziennik",row+1,trials?batchSize:3u);
        header(s,v);
        const auto cmd=trials?batch[row]:e.cmd;
        print(6,24,cmd==Cmd::None?"Brak wpisów":command(cmd),cyan,regular);
        if (e.cmd!=Cmd::None) {
            snprintf(s,sizeof s,"%lu s od startu",static_cast<unsigned long>(e.when/1000));
            right(26,s,muted);
            print(6,52,*e.result.raw?e.result.raw:"—",muted,small,234);
            outcome(s,sizeof s,e);
            print(6,80,s,trials?amber:white,regular,234);
        } else print(6,58,"—",muted,regular);
        if (!trials) bottom(", /: wpis     Back: wróć");
        else if (m.verifying) bottom("Odczyt...     Back: przerwij");
        else if (m.profile!=Profile::Cffb) bottom("P: wybierz profil CFFB");
        else if (!m.obdReady(now)) bottom("Czekam na OBD     I: stan");
        else bottom(", /: DID    T: wyniki");
    }
};
constexpr char menuKeys[]="isptlrdawge";
constexpr unsigned menuCount=sizeof(menuKeys)-1;
constexpr const char* items[]={"I   Diagnostyka","S   Adapter BLE","P   Profil ECU",
    "T   Próby DPF","L   Dziennik USB","R   Wznów odczyty","D   Tryb DEMO","A   TEST AUTO + SD","W   Korekty","G   REGEN RAW","E   Status ECU"};
} // namespace

Event Screen::press(char k,const View& v,uint32_t now) {
    const auto& m=v.monitor;
    if (k=='d') { open(Page::Main); return {m.demo?Action::Live:Action::Demo}; }
    if (m.demo && page!=Page::Main && page!=Page::Details) open(Page::Main);
    const bool prev=k==',' || k==';', next=k=='/' || k=='.';
    if (k=='\b') {
        if (m.streaming) { open(Page::Auto); return {}; }
        bool cancel=page==Page::Trials;
        open(Page::Main);
        return {cancel?Action::Cancel:Action::None};
    }
    if (!m.demo && !m.verifying) {
        if (k=='f') { open(Page::Confirm); return {}; }
        if (k=='h') { open(Page::History); return {}; }
        if (k=='k') { open(Page::Stats); return {}; }
        if (k=='m') { open(Page::Motor); return {}; }
        if (k=='v') { open(Page::Plot); return {}; }
        if (page==Page::History && (next || prev || k==' ')) {
            unsigned n=history.book.size();
            if (n) row=(row+(prev?n-1:1))%n;
            return {};
        }
    }
    if (page==Page::Main || page==Page::Details) {
        if (k==' ' || prev || next || (k=='\r' && m.demo)) {
            open(page==Page::Main?Page::Details:Page::Main);
            return {};
        }
        if (m.demo) return {};
        if (k=='\r') { open(Page::Menu); return {}; }
    }
    if (page==Page::Auto || page==Page::Injectors || page==Page::Signals || page==Page::RegenTest || page==Page::Direct) {
        if (k==' ' || next || prev) {
            const unsigned i=unsigned(page)-unsigned(Page::Auto);
            open(Page(unsigned(Page::Auto)+(i+(prev?4:1))%5));
            return {};
        }
        if (k==13) {
            if (m.streaming) return {Action::Cancel};
            if (m.profile==Profile::Cffb && m.obdReady(now) && !m.verifying) return {Action::Stream};
            return {};
        }
    }
    if (page==Page::Trials && k==' ') {
        rawPage=(rawPage+1)%3;
        row=0;
        return {};
    }
    unsigned n=page==Page::Menu?menuCount:page==Page::Adapters?v.count:
        page==Page::Trials?batchSize+1:page==Page::Log?3:0;
    if (n && (prev || next)) { rawPage=0; row=(row+(prev?n-1:1))%n; return {}; }
    if (k=='\r') {
        switch (page) {
        case Page::Menu: k=menuKeys[row]; break;
        case Page::Adapters:
            if (v.link==Link::Choose && row<v.count && selectionGeneration==v.generation) {
                auto i=row;
                open(Page::Info);
                return {Action::Select,i,v.generation};
            }
            return {};
        case Page::Forget: open(Page::Adapters); return {Action::Scan};
        case Page::Profile:
            open(Page::Info);
            return {m.profile==Profile::Cffb?Action::ProfileObd:Action::ProfileCffb};
        case Page::Trials:
            if (!rawPage && !row && m.profile==Profile::Cffb && m.obdReady(now) && !m.verifying) {
                row=0;
                return {Action::Batch};
            }
            return {};
        default: open(Page::Main); return {};
        }
    }
    const bool cancel=page==Page::Trials && m.verifying;
    if (k=='a' || k=='w' || k=='g' || k=='e') {
        open(k=='e'?Page::Direct:k=='g'?Page::RegenTest:k=='a'?Page::Auto:Page::Injectors);
        return {cancel?Action::Cancel:Action::None};
    }
    if (k=='i') { open(Page::Info); return {}; }
    if (m.streaming) return {};
    switch (k) {
    case 'i':open(Page::Info);break;
    case 's':open(Page::Adapters);selectionGeneration=v.generation;break;
    case 'p':open(Page::Profile);break;
    case 'l':open(Page::Log);break;
    case 't':open(Page::Trials);return {};
    case 'n':if (page==Page::Adapters) open(Page::Forget);else return {};break;
    case 'r':if (m.paused) { open(Page::Info); return {Action::Resume}; }return {};
    case 'd':open(Page::Main);return {Action::Demo};
    default:return {};
    }
    return {cancel?Action::Cancel:Action::None};
}
void Screen::draw(uint16_t* pixels,const View& v,uint32_t now) {
    const auto& m=v.monitor;
    const auto alarm=m.alert(now);
    if (redAlert(alarm) && !wasRed) open(Page::Auto);
    wasRed=redAlert(alarm);
    Canvas c{pixels};
    c.box(0,0,width,height,bg);
    if (m.demo && page!=Page::Details) open(Page::Main);
    if (m.streaming && (page==Page::Main || page==Page::Details ||
        page==Page::Adapters || page==Page::Trials)) open(Page::Auto);
    char s[72];
    switch (page) {
    case Page::Confirm:
        c.header("Panel Wi-Fi",v);
        c.print(6,27,"Na postoju. Restart zatrzyma",white);
        c.print(6,48,"odczyty BLE i zapis CSV.",amber);
        c.print(6,78,"F ponownie otwiera panel.");
        c.bottom("F: panel    Back: anuluj");
        break;
    case Page::Wifi:
        if (*digest) {
            c.print(4,1,"Porównaj SHA-256 z plikiem",amber);
            for (int i=0;i<4;i++) {
                snprintf(s,sizeof s,"%.16s",digest+16*i);
                c.print(12,21+22*i,s,white,regular);
            }
            c.bottom("O: instaluj   Back: anuluj");
        } else {
            c.print(5,2,"DPF 0.10   Wi-Fi",cyan,regular);
            c.print(6,28,apName);
            snprintf(s,sizeof s,"Hasło  %s",password);
            c.print(6,47,s);
            c.print(6,68,"http://192.168.4.1",cyan,regular);
            c.print(6,92,status,amber,small,235);
            c.bottom("F: powrót do pomiarów");
        }
        break;
    case Page::Motor: {
        c.header("M   Silnik ?",v);
        const Cmd ids[]={Cmd::Oil,Cmd::Turbo,Cmd::Intake,Cmd::Battery,Cmd::Map,Cmd::Baro};
        const char* labels[]={"Olej","Turbo","Dolot","Aku","MAP","Atm."};
        for (int i=0;i<6;++i) {
            int x=(i%2)*120,y=24+i/2*21;
            c.print(x+3,y,labels[i],muted);
            c.streamValue(m,ids[i],now,s,sizeof s);
            c.print(x+43,y,s,white,small,x+116,true);
        }
        c.print(4,90,"Doładowanie ?",cyan);
        if (m.validTrial(Cmd::Map,now) && m.validTrial(Cmd::Baro,now)) {
            const auto& map=m.trials[slotOf(Cmd::Map)];
            const auto& bar=m.trials[slotOf(Cmd::Baro)];
            if (uint32_t(bar.when-map.when)<3000)
                snprintf(s,sizeof s,"%ld kPa",long(map.result.value-bar.result.value));
            else snprintf(s,sizeof s,"—");
        } else snprintf(s,sizeof s,"—");
        c.right(90,s,white,130);
        c.bottom("Próbne   A: DPF  H: historia");
        break;
    }
    case Page::History: {
        const auto& b=history.book;
        if (!b.size()) { c.header("Historia",v); c.print(8,51,"Brak zdarzeń"); }
        else {
            const auto& e=b.items[row%b.size()];
            snprintf(s,sizeof s,"H   #%lu",static_cast<unsigned long>(e.id));
            c.header(s,v);
            c.print(5,25,reason(e.end),amber,regular);
            snprintf(s,sizeof s,"%lu min %lu s",static_cast<unsigned long>(e.seconds/60),static_cast<unsigned long>(e.seconds%60));
            c.right(27,s);
            snprintf(s,sizeof s,"%d km",e.km);
            c.print(6,51,e.km>=0?s:"—");
            snprintf(s,sizeof s,"Max %d °C",e.maxC);
            c.right(51,e.maxC>=0?s:"—");
            char a[16]="—",z[16]="—";
            if(e.peak>=0) decimal(a,sizeof a,e.peak);
            if(e.after>=0) decimal(z,sizeof z,e.after);
            snprintf(s,sizeof s,"Sadza  %s > %s g",a,z);
            c.print(6,78,s,cyan,regular,235);
        }
        c.bottom("Spacja: dalej   K: statystyki");
        break;
    }
    case Page::Stats: {
        auto z=history.stats();
        c.header("K   Statystyki",v);
        snprintf(s,sizeof s,"Pełne obserwacje  %d",z.completed);
        c.print(4,24,s,cyan);
        if (z.completed) snprintf(s,sizeof s,"Średnio  %d km   %d:%02d min",z.avgKm,z.avgSec/60,z.avgSec%60);
        else snprintf(s,sizeof s,"Średnia  —");
        c.print(4,46,s);
        if (history.baseKm>=0 && m.validTrial(Cmd::RegenKm,now) &&
            m.trials[slotOf(Cmd::RegenKm)].result.value-history.baseKm>=10) {
            char rate[18]; decimal(rate,sizeof rate,z.rate);
            snprintf(s,sizeof s,"Przyrost  %s g/100 km",rate);
        } else snprintf(s,sizeof s,"Przyrost po 10 km");
        c.print(4,68,s);
        snprintf(s,sizeof s,"Do progu ~%d km",z.remaining);
        c.print(4,90,z.remaining<0?"Prognoza  —":s,amber);
        c.bottom("V: wykres   M: silnik   A: DPF");
        break;
    }
    case Page::Plot: {
        c.header("V   Przed DPF",v);
        for (int y=0;y<3;++y) {
            int top=26+y*39;
            c.box(32,top,202,1,panel);
            snprintf(s,sizeof s,"%d",800-y*400);
            c.print(2,top-5,s,muted);
        }
        for (unsigned i=0;i<history.points;++i) {
            int h=history.graph[i]*78/800;
            if (h>78) h=78;
            c.box(36+3*i,104-h,2,h+1,history.graph[i]>m.settings.high?amber:cyan);
        }
        c.bottom("°C   co 10 s    A: DPF");
        break;
    }
    case Page::Auto:
    case Page::Injectors:
    case Page::Direct:
    case Page::RegenTest:
    case Page::Signals: {
        const bool inj=page==Page::Injectors;
        if (page==Page::Auto && redAlert(alarm)) { c.warning(m,now,sd,alarm); break; }
        if (page==Page::Auto) c.summary(m,0,now,sd);
        else if (page==Page::Direct) {
            c.box(0,0,width,20,panel);
            c.print(4,1,"ECU TEST",amber);
            c.right(1,sd,cyan,145);
            const bool live=m.streaming && m.obdReady(now);
            const auto& mask=m.trials[slotOf(Cmd::Support80)].result;
            const auto& b=m.trials[slotOf(Cmd::Status8B)];
            const char* label="Stan nieznany";
            if (live && mask.status==Status::Ok && !advertises8B(mask)) label="Brak PID 8B";
            if (live && advertises8B(mask) && b.cmd==Cmd::Status8B && now-b.when<25000)
                switch (flag8B(b.result)) {
                case Flag8B::Unsupported: label="Brak flagi DPF"; break;
                case Flag8B::Off: label="Nie trwa"; break;
                case Flag8B::Running: label="Trwa"; break;
                case Flag8B::Passive: label="Pasywna"; break;
                case Flag8B::Active: label="Aktywna"; break;
                default: break;
                }
            c.print(4,22,"DPF",muted);
            c.right(22,label,cyan,48);
            const Cmd ids[]={Cmd::Support80,Cmd::Status8B,Cmd::DirectVW};
            for (unsigned j=0;j<3;++j) {
                const auto cmd=ids[j];
                const auto& e=m.trials[slotOf(cmd)];
                int y=46+j*23;
                c.print(4,y,command(cmd),muted,small);
                if (!live || e.cmd!=cmd || (cmd!=Cmd::Support80 &&
                    e.result.status==Status::Ok && now-e.when>=35000 &&
                    !(cmd==Cmd::Status8B && flag8B(e.result)==Flag8B::Unsupported)))
                    snprintf(s,sizeof s,"—");
                else outcome(s,sizeof s,e);
                c.print(66,y,s,white,small,239);
            }
        }
        else if (page==Page::RegenTest) {
            c.box(0,0,width,20,panel);
            c.print(4,1,"REGEN TEST HEX",amber);
            c.right(1,sd,cyan,145);
            for (unsigned j=0;j<9;++j) {
                const auto cmd=probes[j];
                const auto& e=m.trials[slotOf(cmd)];
                const int x=(j%3)*80,y=20+(j/3)*31;
                c.box(x+1,y+1,78,30,panel);
                c.print(x+4,y,command(cmd)+2,muted,small,x+76);
                Color color=white;
                if (!m.streaming || !m.obdReady(now) || e.cmd!=cmd ||
                    (e.result.status==Status::Ok && now-e.when>=35000)) snprintf(s,sizeof s,"—");
                else if (e.result.status==Status::Ok) {
                    snprintf(s,sizeof s,"%0*X",2*int(dids[slotOf(cmd)].bytes),unsigned(e.result.word));
                    color=cyan;
                } else {
                    color=amber;
                    if (e.result.nrc) snprintf(s,sizeof s,"NRC %02X",unsigned(e.result.nrc));
                    else snprintf(s,sizeof s,"%s",description(e.result.status));
                }
                c.print(x+4,y+14,s,color,small,x+77);
            }
        }
        else {
            c.box(0,0,width,20,panel);
            c.print(4,1,inj?"TEST Korekty":"TEST Dotryski",amber);
            c.right(1,sd,cyan,145);
            const Cmd ids[]={Cmd::Cyl1,Cmd::Cyl2,Cmd::Cyl3,Cmd::Cyl4,
                             Cmd::Post2,Cmd::Post3,Cmd::RegenRaw};
            const char* labels[]={"Cyl. 1?","Cyl. 2?","Cyl. 3?","Cyl. 4?","Dotrysk 2","Dotrysk 3","Stan DPF?"};
            for (int j=0;j<(inj?4:3);++j) {
                int i=j+(inj?0:4);
                int y=23+j*22;
                snprintf(s,sizeof s,"%s %s",labels[i],command(ids[i])+2);
                c.print(4,y,s,muted,small,111);
                c.streamValue(m,ids[i],now,s,sizeof s);
                c.right(y,s,white,114);
                if (inj) {
                    const auto& item=m.trials[slotOf(ids[i])];
                    c.box(4,y+17,230,3,panel);
                    if (item.cmd==ids[i] && item.result.status==Status::Ok && now-item.when<35000 && m.obdReady(now)) {
                        int w=item.result.value*114/300;
                        if(w>114) w=114;
                        if(w< -114) w=-114;
                        c.box(119+(w<0?w:0),y+17,w<0?-w:w,3,w<0?amber:cyan);
                    }
                    c.box(119,y+16,1,5,white);
                }
            }
            if (!inj) c.print(4,89,"Regeneracja: nieznana",amber);
        }
        if (alarm==Alert::Interrupted) c.bottom("Możliwe przerwanie DPF");
        else if (alarm==Alert::Reset) c.bottom("Reset km i spadek sadzy");
        else if (redAlert(alarm)) {
            c.bottom(alarm==Alert::Warm?"DPF: rozgrzewanie ?":"DPF: wysoka temperatura");
            c.box(0,112,width,3,(now/750)%2?0xf800:0x8800);
        }
        else if (v.link==Link::Choose) c.bottom("S: wybierz adapter BLE");
        else if (m.paused) c.bottom("Pauza ECU    R: wznów");
        else if (!m.streaming && v.link!=Link::Connected) c.bottom(linkText(v.link));
        else if (m.streaming) c.bottom(m.obdReady(now)?(page==Page::Auto?"M Silnik  H Log  K Stat  F WiFi":"Enter: stop    Spacja: dalej"):"Brak OBD     Enter: stop");
        else if (m.profile!=Profile::Cffb) c.bottom("P: wybierz CFFB");
        else if (!m.obdReady(now)) c.bottom(m.paused?"R: wznów":"Czekam na OBD     I: stan");
        else c.bottom("Postój!   Enter: start AUTO");
        break;
    }
    case Page::Main:c.dashboard(v,now);break;
    case Page::Details:c.details(v,now);break;
    case Page::Menu: {
        c.header("Na postoju",v);
        unsigned begin=row<4?0:row-3;
        for (unsigned i=0;i<4;i++) {
            bool chosen=i+begin==row;
            int y=23+23*i;
            if (chosen) c.box(4,y,232,21,cyan);
            c.print(9,y+1,items[i+begin],chosen?bg:white);
        }
        c.bottom("; .: wybór    Enter: otwórz");
        break;
    }
    case Page::Info:
        c.header("Diagnostyka",v);
        c.print(6,24,m.elmReady?(v.fallback?"ELM OK  FFF0":"ELM OK  E781"):"ELM —",cyan);
        c.right(24,profileName(m.profile));
        c.print(6,42,"Silnik",muted);
        c.datum(m.data,Metric::Rpm,42,now,white,95);
        c.print(6,60,"Płyn",muted);
        c.datum(m.data,Metric::Coolant,60,now,white,95);
        if (m.answered) snprintf(s,sizeof s,"Odp. %lu s",static_cast<unsigned long>((now-m.lastAnswer)/1000));
        else snprintf(s,sizeof s,"Odp. —");
        c.print(6,82,s,muted);
        snprintf(s,sizeof s,"Błędy %u",m.errors);
        c.right(82,s,m.errors?amber:muted);
        c.bottom(m.paused?"R: wznów    Back: wróć":"P: profil    T: próby    L: log");
        break;
    case Page::Adapters:
        c.header("Adapter",v);
        if (selectionGeneration!=v.generation) { selectionGeneration=v.generation; row=0; }
        if (v.link==Link::Choose && v.count) {
            for (unsigned i=0;i<v.count && i<slots;i++) {
                auto p=v.choices[i];
                snprintf(s,sizeof s,"%s  #%04X  %d dBm",p.ios?"IOS-Vlink":"iCar Pro",unsigned(p.tag),p.rssi);
                if (i==row) c.box(4,23+22*i,232,21,cyan);
                c.print(8,24+22*i,s,i==row?bg:white,small,232);
            }
            c.bottom("; .: wybór  Enter: OK  N: skan");
        } else {
            c.print(6,35,v.saved?"Adapter zapamiętany":"Szukam Vgate...",white,regular,234);
            c.print(6,66,"Odłącz aplikację telefonu",muted);
            c.bottom("N: nowy skan    Back: wróć");
        }
        break;
    case Page::Forget:
        c.header("Nowy skan",v);
        c.print(6,34,"Zapomnieć adapter?",amber,regular);
        c.print(6,65,"Profil CFFB",muted);
        c.bottom("Enter: skanuj    Back: anuluj");
        break;
    case Page::Profile:
        c.header("Profil ECU",v);
        c.print(6,27,m.profile==Profile::Basic?"OBD  >  CFFB":"CFFB  >  OBD",cyan,regular);
        c.print(6,55,"Passat B7   2.0 TDI",white);
        c.print(6,78,"03L906018PS / 2292",muted);
        c.bottom("Postój!   Enter: zmień   Back: nie");
        break;
    case Page::Trials:
    case Page::Log:c.history(v,page==Page::Trials,row,now,rawPage);break;
    }
}
} // namespace adv
