// Draw screens and handle touch gestures.
#include "screen.h"
#include <stdlib.h>
#include <initializer_list>
#include <string.h>

namespace ui {
using namespace dpf;
namespace {
using Color=uint16_t;
constexpr Color rgb(unsigned r,unsigned g,unsigned b) { return ((r>>3)<<11)|((g>>2)<<5)|(b>>3); }
constexpr Color bg=rgb(7,9,12), tile=rgb(19,35,48), muted=rgb(166,192,209),
    white=rgb(245,250,255), mint=rgb(69,231,195), blue=rgb(91,179,255),
    amber=rgb(255,176,48), red=rgb(239,68,68),green=rgb(34,197,94);
struct Glyph { uint16_t code,offset; uint8_t advance; int8_t x,y; uint8_t w,h; };
#include "font.inc"
#include "dash.inc"
struct Face {
    const Glyph* glyphs;
    const uint8_t* pixels;
    unsigned count;
    const Glyph& next(const char*& p) const {
        unsigned c=uint8_t(*p++);
        if (c>=192) {
            unsigned n=c>=224?2:1;
            c &= n==2?15:31;
            while (n-- && *p) c=c*64+(uint8_t(*p++)&63);
        }
        unsigned low=0,high=count;
        while (low<high) {
            unsigned mid=(low+high)/2;
            if (glyphs[mid].code<c) low=mid+1; else high=mid;
        }
        return glyphs[low<count && glyphs[low].code==c ? low : 0];
    }
    int width(const char* p) const {
        int result=0;
        while (*p) result+=next(p).advance;
        return result;
    }
};
template<size_t N> constexpr Face face(const Glyph (&g)[N],const uint8_t* data) {
    return {g,data,N};
}
constexpr Face small=face(g14,alpha14), normal=face(g18,alpha18),
               tiny=face(g11,alpha11), caption=face(g12,alpha12),
               headline=face(g23,alpha23), digits=face(g30,alpha30), big=face(g36,alpha36);

Color blend(Color a,Color b,int amount) {
    const int inv=15-amount;
    return (((a>>11)*inv+(b>>11)*amount)/15<<11) |
        (((a>>5&63)*inv+(b>>5&63)*amount)/15<<5) | (((a&31)*inv+(b&31)*amount)/15);
}
struct Label {
    const char *pl, *en;
    const char* get(bool english) const { return english ? en : pl; }
};
// Shared telemetry and history use stable Polish strings in exported files.
const char* displayText(bool english,const char* value) {
    if(!english) return value;
    static constexpr Label labels[]={
        {"Szukam","Scanning"},
        {"Wybierz BLE","Select BLE"},
        {"Łączę","Connecting"},
        {"Połączono","Connected"},
        {"Ponawiam","Retrying"},
        {"Błąd GATT","GATT error"},
        {"Pauza","Paused"},
        {"Wył.","Off"},
        {"SD gotowa","SD ready"},
        {"Brak SD","No SD"},
        {"SD folder","SD folder"},
        {"SD plik","SD open"},
        {"SD zapis","SD write"},
        {"SD kontrola","SD verify"},
        {"Luki SD","SD gaps"},
        {"W toku","Active"},
        {"Reset km","Km reset"},
        {"Przerwa?","Paused?"},
        {"Brak danych","No data"},
        {"Fragment","Partial"},
        {"Panel na postoju","Parked mode"},
        {"Błąd Wi-Fi. Wróć","Wi-Fi error. Go back"},
        {"Anulowano","Cancelled"},
        {"Błąd OTA","OTA error"},
        {"obr/min","rpm"},
        {"mg/skok","mg/stroke"},
        {"Czekam","Waiting"},
        {"Błąd ELM","ELM error"},
        {"Odmowa","Denied"},
        {"ECU czeka","Pending"},
        {"Przepełnienie","Overflow"},
        {"Inny ECU","Other ECU"},
        {"Brak 7E8","No 7E8"},
        {"Inne ID","Other ID"},
        {"Długość","Length"},
        {"Wiele ramek","Multi-frame"},
        {"Zerwano BLE","BLE lost"},
        {"Zakres","Range"},
    };
    for(const auto& l:labels) if(!strcmp(value,l.pl)) return l.en;
    return value;
}
void decimalPoint(char* number,bool english) {
    if(english) if(auto comma=strchr(number,',')) *comma='.';
}
#include "faults.inc"
struct Canvas {
    Color* frame;
    int top,bottom;
    bool english;
    void box(int x,int y,int w,int h,Color color) {
        for (int j=y<top?top:y;j<bottom && j<y+h;++j) for (int i=x<0?0:x;i<240 && i<x+w;++i) frame[(j-top)*240+i]=color;
    }
    void text(int x,int y,const char* s,Color color=white,Face font=small,int end=240) {
        while (*s) {
            const auto& g=font.next(s);
            if (x+g.advance>end) return;
            unsigned offset=g.offset;
            int left=0,alpha=0;
            for (int j=0;j<g.h;++j) for (int i=0;i<g.w;++i) {
                if (!left) {
                    const auto packed=font.pixels[offset++];
                    left=(packed>>4)+1;
                    alpha=packed&15;
                }
                --left;
                const int px=x+g.x+i,py=y+g.y+j;
                if (alpha && px>=0 && px<end && py>=top && py<bottom) {
                    auto& dst=frame[(py-top)*240+px];
                    dst=alpha==15 ? color : blend(dst,color,alpha);
                }
            }
            x+=g.advance;
        }
    }
    void right(int x,int y,const char* s,Color color=white,Face f=small) {
        text(x-f.width(s),y,s,color,f);
    }
    void mid(int x,int y,const char* s,Color c=white,Face f=small) {
        text(x-f.width(s)/2,y,s,c,f);
    }
    void roundBox(int x,int y,int w,int h,int radius,Color c) {
        for(int i=0;i<h;i++){
            int dy=radius-(i<h-1-i?i:h-1-i), cut=0;
            if(dy>0) while(cut<radius && (radius-cut)*(radius-cut)+dy*dy>radius*radius) ++cut;
            box(x+cut,y+i,w-2*cut,1,c);
        }
    }
    // Elliptical falloff in RGB565. Work on one scanline at a time.
    void halo(int cy,int radius,Color base,Color light) {
        for(int y=cy-radius;y<=cy+radius;y++){
            if(y<top || y>=bottom) continue;
            int k=(y-cy)*128/radius;
            for(int x=0;x<240;x++){
                int f=16384-k*k-(x-120)*(x-120);
                if(f>0) {
                    // Ordered dithering avoids rings on the 16-bit panel.
                    constexpr int bayer[]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
                    int k=((f*f>>20)*15+16*bayer[(y&3)*4+(x&3)])>>8;
                    frame[(y-top)*240+x]=blend(base,light,k);
                }
            }
        }
    }
    void bootScreen(uint32_t t,const View& v) {
        auto rise=[t](int start,int duration){
            int dt=int(t)-start;
            if(dt<=0) return 0;
            if(dt>=duration) return 255;
            int u=dt*255/duration;
            return u*u*(765-2*u)/65025;
        };
        auto fade=[&](int start,Color c){return blend(bg,c,rise(start,480)/17);};
        halo(98,125,bg,fade(0,rgb(20,54,94)));
        // A sweep across the filter cells marks startup, independent of ECU readings.
        for(int x=0;x<11;++x) for(int y=0;y<7;++y){
            int k=rise(60+x*52+y*27,320);
            int glow=abs(12*x+3*y-int(t%1800)/8+35);
            Color cell=blend(blue,mint,x*15/10);
            if(glow<22) cell=blend(cell,white,12-glow/2);
            roundBox(55+x*12,52+y*12,10,10,2,blend(bg,cell,k/17));
        }
        mid(120,180+(255-rise(580,520))/32,"DPF MONITOR",fade(580,white),headline);
        int w=rise(800,720)*96/255;
        if(w>62){box(120-w,244,w-62,1,fade(700,red));box(182,244,w-62,1,fade(700,red));}
        mid(120,235,"0.31 TEST",fade(850,white),small);
        roundBox(32,278,176,4,2,tile);
        int n=rise(120,2760)*176/255;
        if(n>4) roundBox(32,278,n,4,2,red);
        mid(120,289,t<720?(english?"Starting up":"Start systemu"):t<1350?(english?"Initializing DPF":"Inicjalizacja DPF"):displayText(english,linkText(v.link)),muted,caption);
    }
    void filter(Color accent,bool hot,int pulse,uint32_t now,int pct) {
        const Color edge=hot?rgb(255,97,88):rgb(152,165,184);
        const Color dark=hot?rgb(47,6,9):rgb(30,40,59);
        const Color light=hot?rgb(201,51,53):rgb(217,227,241);
        const Color inlet=hot?rgb(120,35,38):rgb(118,135,157);
        for(int y=0;y<76;y++){
            int cut=y<24?24-y:y>51?y-51:0;
            int k=y<12?96+y*12:y<33?240-(y-12)*160/21:y<60?80-(y-33)*80/27:(y-60)*80/15;
            Color metal=blend(dark,light,k/16);
            if(y>=25 && y<=50) box(10,73+y,220,1,blend(inlet,dark,(y-25)*13/25));
            box(41+cut,73+y,158-2*cut,1,y==0||y==75?edge:metal);
            if(73+y>=top && 73+y<bottom && y && y<75 && k%16) {
                Color highlight=blend(dark,light,k/16+1);
                for(int i=42+cut;i<198-cut;i++)
                    if(((i*7+y*11)&15)<k%16) frame[(73+y-top)*240+i]=highlight;
            }
            if(cut){
                box(41+cut,73+y,1,1,edge);box(198-cut,73+y,1,1,edge);
            }
            for(int x:{65,173}) box(x,73+y,2,1,blend(metal,white,4));
        }
        for(int x:{35,199}){
            box(x,92,6,37,edge); box(x+1,93,4,35,bg);
        }
        roundBox(73,81,94,59,5,edge);
        roundBox(74,82,92,57,4,rgb(6,12,16));
        for(int col=0;col<12;col++) for(int row=0;row<8;row++){
            int power=pct*12-col*100;
            Color unlit=hot?rgb(84,17,21):blend(rgb(19,26,30),accent,1);
            Color lit=hot?blend(red,rgb(255,164,45),(pulse+row+col)%8):blend(bg,accent,10);
            int level=power<=0?0:power>=100?15:power*15/100;
            int x=76+col*88/12;
            box(x,84+row*7,((col+1)*88/12-col*88/12)-1,5,blend(unlit,lit,level));
        }
        if(hot) for(int i=0;i<6;i++){
            int dx=(now/30+i*10)%60;
            roundBox(168+dx,104+(i*7)%13,4,4,2,blend(dark,rgb(255,147,76),15-dx/5));
        }
    }
    void menuTile(int i,const char* label,Color tint) {
        int x=6+116*(i%2), y=42+i/2*46;
        roundBox(x,y,111,40,8,rgb(44,57,73));
        roundBox(x+1,y+1,109,38,7,rgb(18,26,37));
        int a=x+8,b=y+12;
        auto bar=[&](int l,int top,int w,int h){box(a+l,b+top,w,h,tint);};
        switch(i){
        case 0: for(int u=0;u<3;u++)for(int j=0;j<3;j++)bar(u*5,j*5,4,4);break;
        case 1: bar(1,4,13,9);bar(3,6,9,5);bar(4,1,6,2);bar(7,3,1,2);bar(0,6,1,5);break;
        case 2: for(int j=0;j<4;j++)bar(j*4,2+(j*5)%8,2,13-(j*5)%8);break;
        case 3: roundBox(a,b,15,15,7,tint);roundBox(a+2,b+2,11,11,5,rgb(18,26,37));bar(7,3,1,5);bar(7,7,4,1);break;
        case 4: bar(2,2,11,11);box(a+4,b+4,7,7,rgb(18,26,37));for(int j=0;j<3;j++)bar(j*4+3,0,1,15);break;
        case 5: bar(7,0,2,16);for(int j=0;j<8;j++){bar(3+j,4+j,2,1);bar(3+j,11-j,2,1);if(j<4){bar(8+j,j,2,1);bar(8+j,15-j,2,1);}}break;
        case 6: bar(2,4,12,11);bar(5,1,9,4);for(int j=0;j<3;j++)box(a+6+j*3,b+2,1,4,bg);break;
        case 7:
            for(int j=0;j<3;j++){bar(0,2+j*5,15,1);bar(j==1?9:3,j*5,4,5);}
            break;
        }
        text(x+29,y+12,label,white,caption,x+110);
    }
    void dots(int selected,Color accent) {
        int x=86;
        for(int i=0;i<6;i++) {
            int w=i==selected?14:5;
            roundBox(x,304,w,5,1,i==selected?accent:rgb(75,85,91));x+=w+6;
        }
    }
    void button(int x,int y,int w,const char* s,Color c=mint) {
        roundBox(x,y,w,40,8,tile); mid(x+w/2,y+11,s,c);
    }
    void titleLines(const char* s) {
        for(int i=0;i<5 && *s;++i){
            const char *end=s,*space=nullptr;
            int width=0;
            while(*end){
                auto next=end;
                width+=caption.next(next).advance;
                if(width>220) break;
                if(*end==' ') space=end;
                end=next;
            }
            if(*end && space && i<4) end=space;
            char line[180]{};
            if(end==s || size_t(end-s)>=sizeof line) return;
            memcpy(line,s,end-s);
            mid(120,119+i*17,line,white,caption);
            s=end;
            while(*s==' ') ++s;
        }
    }
    void pair(int y,const char* label,const char* value,Color color=white) {
        box(10,y+26,220,1,tile);
        int end=222-small.width(value);
        Face f=small.width(label)<=end-10?small:caption.width(label)<=end-10?caption:tiny;
        text(10,y+(f.pixels==small.pixels?3:5),label,muted,f,end);
        right(230,y+3,value,color);
    }
};
constexpr Page carousel[]={Page::Main,Page::Details,Page::Engine,Page::Inject,Page::History,Page::Raw};
int slide(Page page) {
    for(int i=0;i<6;i++) if(carousel[i]==page) return i;
    return -1;
}
constexpr Label menu[]={
        {"Dane DPF","DPF data"},
        {"Silnik","Engine"},
        {"Wtryski","Injectors"},
        {"Historia","History"},
        {"Flagi ECU","ECU flags"},
        {"Adapter BLE","BLE adapter"},
        {"Logi SD","SD logs"},
        {"Ustawienia","Settings"}};
constexpr Label states[]={
        {"BRAK DANYCH","NO DATA"},
        {"NORMALNA","NORMAL"},
        {"ZBLIŻA SIĘ","NEAR LIMIT"},
        {"GRZANIE","WARM-UP"},
        {"WYPALANIE","REGEN"},
        {"WYPALANIE","REGEN"},
        {"PASYWNA?","PASSIVE?"},
        {"PRZERWA?","PAUSED?"},
        {"RESET KM","KM RESET"}};
constexpr Color colors[]={muted,green,amber,red,red,red,blue,rgb(245,207,30),mint};
constexpr Cmd flags[]={Cmd::Support80,Cmd::Status8B,Cmd::DirectVW,Cmd::RegenRaw,Cmd::RegenLevel,Cmd::RegenRequest,Cmd::RegenLock,Cmd::RegenDuration,Cmd::Interrupted,Cmd::Inhibited,Cmd::ServiceStatus,Cmd::RegenStats};
}
Event Screen::input(const View& v,bool down,board::Point pt,uint32_t now) {
    if(down) {
        if(!pressed) start=pt;
        pressed=true; last=pt; seen=now; return {};
    }
    if(!pressed || now-seen<65) return {};
    pressed=false;
    int x=start.x,y=start.y;
    if(page==Page::Boot) {open(Page::Main);return {};}
    if(page==Page::Wifi) return {};
    int current=slide(page);
    if(current>=0 && !v.monitor.demo && abs(last.x-x)>52 && abs(last.y-y)<40) {
        open(carousel[(current+(last.x<x?1:5))%6]);return {};
    }
    if(abs(last.y-y)>32 || abs(last.x-x)>32) return {};
    if(page==Page::Main) {
        if(v.monitor.demo) return {Action::Live};
        if(v.link==Link::Choose) open(Page::Adapters);
        else if(v.link==Link::Paused) return {Action::Resume};
        else if(y>=278 && x<95) open(Page::Log);
        else open(Page::Menu);
        return {};
    }
    if(y>=274) {
        if(x<76) open(Page::Main);
        else if(x>=164) open(Page::Menu);
        else if(page==Page::History) index=(index+1)%((history.book.size()+4)/5+(!history.book.size()));
        else if(page==Page::Raw) index^=1;
        else if(page==Page::Faults){
            if(faultTab<5 && !confirmation && detail<0){
                unsigned count=v.faults[faultTab].count;
                if(count>3) index=(index+1)%((count+2)/3);
            }
        }
        return {};
    }
    if(page==Page::Faults){
        if(v.scanning) return {};
        if(confirmation && confirmation!=v.reportId) { open(Page::Faults); return {}; }
        if(confirmation){
            if(y>=228 && y<268){
                auto id=confirmation;
                confirmation=0;
                if(x>=6 && x<118 && last.x>=6 && last.x<118 && last.y>=228 && last.y<268 && id==v.reportId && id==archived && clearable(v,target)){
                    open(Page::Faults);
                    return {Action::ClearDtc,target,id};
                }
            }
            return {};
        }
        if(faultTab==5){
            if(y>=42 && y<204 && (y-42)%27<26){
                unsigned row=(y-42)/27;
                faultTab=row?row-1:6;
                index=0;
            } else if(y>=228 && y<268 && v.link==Link::Connected && v.monitor.elmReady && !v.monitor.demo)
                return {Action::ReadDtc};
        } else if(y>=228 && y<268){
            if(x<120){
                if(detail>=0) detail=-1;
                else open(Page::Faults);
            } else if(x>=128 && x<234 && detail>=0 && faultTab<5 && faultTab!=2 &&
                      unsigned(detail)<v.faults[faultTab].count && archived==v.reportId &&
                      v.link==Link::Connected && v.monitor.obdReady(now)){
                auto rx=v.faults[faultTab].source[detail];
                if(rx==8 || rx==9){
                    target=rx-8+(faultTab>=3?2:0);
                    if(clearable(v,target)) confirmation=v.reportId;
                }
            }
        } else if(faultTab<5 && detail<0 && y>=80 && y<200){
            unsigned row=index*3+(y-80)/40;
            if(row<v.faults[faultTab].count) detail=int(row);
        }
        return {};
    }
    if(page==Page::Menu && y>=226 && y<266 && x>=10 && x<230) open(Page::Faults);
    else if(page==Page::Menu && y>=42 && y<226 && (y-42)%46<40) {
        constexpr Page destinations[]={Page::Details,Page::Engine,Page::Inject,Page::History,
            Page::Raw,Page::Adapters,Page::Log,Page::Settings};
        open(destinations[(y-42)/46*2+(x>=120)]);
    } else if(page==Page::Settings && x>=10 && x<230 && y>=46 && y<254 && (y-46)%52<40) {
        switch((y-46)/52){
        case 0: english=!english; break;
        case 1: open(Page::WifiAsk); break;
        case 2: alertBg=!alertBg; break;
        case 3: open(Page::DemoAsk); break;
        }
    } else if(page==Page::Adapters) {
        if(y>=48 && y<224 && v.link==Link::Choose && unsigned((y-48)/44)<v.count) {
            open(Page::Main); return {Action::Select,unsigned((y-48)/44),v.generation};
        }
        if(y>=229) return {v.link==Link::Paused?Action::Resume:Action::Scan};
    } else if(page==Page::Log && y>=226) {
        return {v.link==Link::Paused?Action::Resume:v.monitor.streaming?Action::Cancel:Action::Stream};
    } else if(y>=201 && y<251) {
        if(page==Page::WifiAsk) wifiRequest=true;
        if(page==Page::DemoAsk) {open(Page::Main);return {Action::Demo};}
    }
    return {};
}
void Screen::draw(uint16_t* pixels,const View& v,uint32_t now,int top,int bottom) {
    Canvas c{pixels,top,bottom,english};
    const Monitor& m=v.monitor;
    if(page==Page::Boot && now-boot>=3100) open(Page::Main);
    Alert a=m.alert(now);
    if(m.heat(now)==Heat::Hot && a!=Alert::Burn && a!=Alert::Reset) a=Alert::Thermal;
    if(m.demo) a=m.data.regen.get(now)==RegenState::Active?Alert::Burn:Alert::Normal;
    Color accent=colors[unsigned(a)];
    bool hot=redAlert(a);
    int pulse=abs(int(now%1600)-800)*15/800;
    c.box(0,0,240,320,hot && alertBg?blend(rgb(48,4,5),rgb(130,12,16),pulse):bg);
    if(page==Page::Boot) {c.bootScreen(now-boot,v);return;}
    char buf[64],num[32];
    auto format=[&](Cmd cmd){
        Metric metric=dids[slotOf(cmd)].metric;
        bool demo=m.demo && m.data.get(metric).fresh(now);
        if(!demo && !m.validTrial(cmd,now)) {strcpy(buf,"—");return;}
        int n=demo?m.data.get(metric).value:m.trials[slotOf(cmd)].result.value;
        if(fractional(metric)) decimal(num,sizeof num,n);
        else snprintf(num,sizeof num,"%d",n);
        decimalPoint(num,english);
        snprintf(buf,sizeof buf,"%s %s",num,displayText(english,unit(metric)));
    };
    auto stats=history.stats();
    if(page==Page::Main) {
        int pct=m.demo?83:m.percent(now);
        Color base=hot && alertBg?blend(rgb(32,4,5),rgb(75,6,6),pulse):blend(bg,accent,1);
        c.box(0,0,240,320,base);
        c.halo(111,118,base,hot?rgb(124,21,23):blend(base,accent,3));
        c.box(0,0,240,26,blend(base,bg,8));
        c.box(0,26,240,1,blend(base,white,2));
        c.roundBox(9,9,8,8,4,m.obdReady(now)?green:amber);
        c.text(22,6,m.demo?"DEMO":m.obdReady(now)?"OBD2":displayText(english,linkText(v.link)),white,tiny,92);
        Color ink=hot?white:mint;
        const int w=normal.width("DPF")+normal.width(" MONITOR");
        c.text(120-w/2,30,"DPF",ink,normal);
        c.text(120-w/2+normal.width("DPF"),30," MONITOR",white,normal);
        c.mid(120,51,"v0.31",muted,tiny);
        for(int i=0;i<32;++i){
            auto tone=blend(base,ink,2+i/4);
            c.box(59+i,57,1,1,tone);c.box(180-i,57,1,1,tone);
        }
        if(m.validTrial(Cmd::Battery,now)){
            int n=(m.trials[slotOf(Cmd::Battery)].result.value+5)/10;
            snprintf(buf,sizeof buf,(english?"%d.%d V":"%d,%d V"),n/10,n%10);
        } else strcpy(buf,"— V");
        c.right(231,6,buf,white,tiny);
        c.filter(accent,hot,pulse,now,pct);
        constexpr Label labels[]={
        {"BRAK DANYCH","NO DATA"},
        {"NORMALNA PRACA","NORMAL OPERATION"},
        {"BLISKO PROGU","NEAR LIMIT"},
        {"ROZGRZEWANIE","WARMING UP"},
        {"WYPALANIE AKTYWNE","REGEN ACTIVE"},
        {"WYPALANIE","REGEN"},
        {"PASYWNA?","PASSIVE?"},
        {"PRZERWA?","PAUSED?"},
        {"RESET DYSTANSU","DISTANCE RESET"}};
        const char* statusLabel=v.link==Link::Choose?(english?"SELECT BLE":"WYBIERZ BLE"):v.link==Link::Paused?(english?"TAP TO RESUME":"DOTKNIJ, ABY WZNOWIĆ"):labels[unsigned(a)].get(english);
        c.roundBox(33,162,174,23,11,accent);
        c.roundBox(34,163,172,21,10,hot?rgb(115,17,17):base);
        c.mid(120,166,statusLabel,hot?white:accent,caption);
        if(pct>=0) snprintf(buf,sizeof buf,"%d%%",pct); else strcpy(buf,"—");
        c.mid(64,194,buf,white,big);
        format(Cmd::Inlet);
        char* space=strchr(buf,' ');
        if(space) memmove(space,space+1,strlen(space));
        c.mid(176,199,buf,hot?rgb(255,98,94):white,digits.width(buf)>112?headline:digits);
        format(Cmd::Calc114F);
        if(pct>=0 && strlen(buf)<22) strcat(buf,(english?" soot":" sadzy"));
        c.mid(64,237,buf,muted,caption);
        format(Cmd::DeltaP);
        snprintf(num,sizeof num,"ΔP %.23s",buf);
        c.mid(176,237,num,muted,caption);
        c.roundBox(17,263,206,8,4,blend(base,white,2));
        if(pct>0) c.roundBox(17,263,206*pct/100,8,pct<4?0:4,accent);
        format(Cmd::RegenKm);
        c.text(17,277,(english?"Since last regen":"Od ost. wypalania"),muted,caption);
        c.right(223,277,buf,white,caption);
        c.text(10,300,m.demo?(english?"Exit":"Wyjdź"):displayText(english,sd),!strcmp(sd,"CSV OFF")?muted:(!strcmp(sd,"SD OK")?mint:amber),tiny);
        c.right(230,300,"Menu  >",white,tiny);
        if(hot && alertBg) {
            for(int x:{0,238}) c.box(x,0,2,320,accent);
            for(int y:{0,318}) c.box(0,y,240,2,accent);
        }
        c.dots(0,accent);
        return;
    }
    if(page==Page::Wifi){
        c.mid(120,18,"Wi-Fi  /  DPF",mint,normal);
        if(*digest){
            c.mid(120,58,(english?"Compare SHA-256":"Porównaj SHA-256"),amber);
            for(int i=0;i<4;i++){snprintf(buf,sizeof buf,"%.16s",digest+16*i);c.mid(120,96+i*28,buf,white);}
            c.button(6,264,108,(english?"Cancel":"Anuluj"));c.button(124,264,108,(english?"Confirm":"Zatwierdź"),amber);
        } else {
            c.mid(120,54,displayText(english,status),amber);
            c.mid(120,94,apName,white,normal);
            c.mid(120,124,(english?"Password (no spaces)":"Hasło bez spacji"),muted);
            snprintf(buf,sizeof buf,"%.4s %.4s",password,strlen(password)==8?password+4:"");
            c.mid(120,146,buf,white,digits);
            c.mid(120,198,"192.168.4.1",mint,normal);
            c.button(10,264,220,(english?"Resume readings":"Wróć do pomiarów"));
        }
        return;
    }
    const char* title=page==Page::Menu?"Menu":page==Page::DemoAsk?"DEMO":
        page==Page::Faults?(english?"Faults":"Błędy"):page==Page::Settings?(english?"Settings":"Ustawienia"):menu[unsigned(page)-unsigned(Page::Details)].get(english);
    c.text(10,7,title,white,normal);
    const char* badge=page==Page::Faults?"OBD+UDS":states[unsigned(a)].get(english);
    c.right(231,10,badge,hot?white:accent);
    c.box(10,34,220,2,accent);
    c.button(5,275,70,"DPF"); c.button(165,275,70,"Menu");
    if(slide(page)>0 && page!=Page::Raw && page!=Page::History) c.dots(slide(page),accent);
    if(page==Page::Menu){
        for(int i=0;i<8;i++) c.menuTile(i,menu[i].get(english),accent);
        c.button(10,226,220,english?"Faults OBD + UDS":"Błędy OBD + UDS",amber);
    } else if(page==Page::Faults){
        constexpr Label groups[]={{"Zapisane","Stored"},{"Oczekujące","Pending"},{"Permanentne","Permanent"},
            {"Silnik UDS","Engine UDS"},{"Skrzynia UDS","Gearbox UDS"}};
        if(confirmation && confirmation==v.reportId){
            snprintf(buf,sizeof buf,"%s  7E%u",target>=2?"UDS":"OBD-II",target%2);
            c.mid(120,49,buf,amber,normal);
            c.mid(120,91,english?"Clear all ECU codes?":"Kasować kody ECU?",white);
            c.mid(120,120,english?"Freeze data may be lost":"Możliwa utrata ramek",amber,caption);
            c.mid(120,142,english?"Readiness may reset":"Możliwy reset testów",amber,caption);
            c.mid(120,177,english?"Ignition ON, engine OFF":"Zapłon ON, silnik OFF",mint,caption);
            c.button(128,228,106,english?"Cancel":"Anuluj");
            c.button(6,228,112,english?"Clear":"Kasuj",amber);
        } else if(faultTab==5){
            for(int i=0;i<6;++i){
                int y=42+i*27;
                c.roundBox(6,y,228,25,5,tile);
                c.text(12,y+4,i?groups[i-1].get(english):(english?"MIL / Frame 0":"MIL / Ramka 0"),white,caption);
                const auto status=i?v.faults[i-1].status:v.snapshot[0].status;
                if(status==Status::Ok){
                    if(i) snprintf(buf,sizeof buf,"%u",unsigned(v.faults[i-1].count));
                    else snprintf(buf,sizeof buf,"%s",v.snapshot[0].value&128?"ON":"OFF");
                } else strcpy(buf,status==Status::Waiting?"—":"N/D");
                c.right(213,y+4,buf,status==Status::Ok && (i?v.faults[i-1].count:v.snapshot[0].value&128)?amber:mint,caption);
                c.right(231,y+4,">",muted,caption);
            }
            const char* message=v.scanning?(english?"Reading...":"Odczyt..."):
                v.failure!=Status::Waiting?displayText(english,description(v.failure)):
                v.clearResult==Status::Ok?(english?"Clear accepted":"Kasowanie przyjęte"):
                v.clearResult==Status::Range?(english?"Stop engine":"Wyłącz silnik"):
                v.clearResult!=Status::Waiting?(english?"Clear unconfirmed":"Brak potwierdzenia"):
                v.link!=Link::Connected || !m.elmReady?(english?"Connect OBD":"Połącz OBD"):report;
            c.mid(120,206,message,muted,caption);
            c.button(6,228,228,english?"Scan faults":"Skanuj błędy",!v.scanning && v.link==Link::Connected && m.elmReady?mint:muted);
        } else {
            c.button(6,228,112,english?"Back":"Wróć");
            if(faultTab==6){
                constexpr Label names[]={{"Kod ramki","Frame DTC"},{"Obroty","RPM"},{"Płyn","Coolant"},{"Obciążenie","Load"}};
                c.mid(120,44,english?"Freeze frame 0":"Ramka 0",mint);
                for(unsigned j=1;j<=4;++j){
                    auto& r=v.snapshot[j];
                    if(r.status!=Status::Ok) strcpy(buf,"N/D");
                    else if(j==1){ char code[6]; formatCode(code,r.value); strcpy(buf,r.value?code:"—"); }
                    else snprintf(buf,sizeof buf,"%ld%s",long(r.value),j==3?" °C":j==4?" %":"");
                    c.pair(78+(j-1)*32,names[j-1].get(english),buf);
                }
            } else {
                const auto& list=v.faults[faultTab];
                if(faultTab>=3){
                    snprintf(buf,sizeof buf,"%s / 7E%u",groups[faultTab].get(english),faultTab-3);
                    c.mid(120,48,buf,mint,caption);
                } else c.mid(120,48,groups[faultTab].get(english),mint);
                if(!list.count) c.mid(120,119,list.status==Status::Waiting?(english?"No reading":"Brak odczytu"):list.status==Status::Ok?(english?"No codes":"Brak kodów"):
                    displayText(english,description(list.status)),white);
                else if(detail>=0 && unsigned(detail)<list.count){
                    auto code=list.codes[detail];
                    auto rx=list.source[detail];
                    char name[6];formatCode(name,code);
                    if(faultTab>=3) snprintf(buf,sizeof buf,"%04X%02X  /  7E%X",unsigned(code),unsigned(list.subtype[detail]),unsigned(rx));
                    else snprintf(buf,sizeof buf,"%s  /  7E%X",name,unsigned(rx));
                    c.mid(120,84,buf,amber);
                    auto info=lookup(code);
                    if(faultTab>=3){
                        c.mid(120,117,faultState(list,detail,english),white);
                        snprintf(buf,sizeof buf,"Status 0x%02X",unsigned(list.flags[detail]));
                        c.mid(120,144,buf,muted);
                    } else if(info){
                        c.mid(120,117,info->group.get(english),white);
                        c.mid(120,144,info->message.get(english),muted,caption);
                    } else c.mid(120,130,english?"No description":"Brak opisu",muted);
                    if(faultTab!=2 && (rx==8 || rx==9) && v.failure==Status::Waiting){
                        bool saved=archived && archived==v.reportId;
                        c.mid(120,186,saved?report:(english?"SD report required":"Wymagany raport SD"),muted,caption);
                        c.button(128,228,106,english?"Clear ECU":"Kasuj ECU",saved && m.obdReady(now)?amber:muted);
                    }
                } else {
                    for(unsigned i=0;i<3 && index*3+i<list.count;++i){
                        unsigned j=index*3+i;
                        int y=80+40*i;
                        char name[6];formatCode(name,list.codes[j]);
                        if(faultTab>=3) snprintf(buf,sizeof buf,"%04X%02X  %s",unsigned(list.codes[j]),unsigned(list.subtype[j]),faultState(list,j,english));
                        else snprintf(buf,sizeof buf,"%s   7E%X",name,unsigned(list.source[j]));
                        c.roundBox(6,y,228,37,8,tile);
                        c.text(14,y+10,buf,amber,caption);
                        c.right(225,y+10,">",mint);
                    }
                    if(list.count>3) c.button(81,275,78,english?"Next":"Dalej");
                }
            }
        }
    } else if(page==Page::Settings){
        c.button(10,46,220,english?"Language: English / PL":"Język: Polski / EN");
        c.button(10,98,220,english?"Wi-Fi panel":"Panel Wi-Fi");
        c.button(10,150,220,english?(alertBg?"Flashing screen: ON":"Flashing screen: OFF"):
                                    (alertBg?"Miganie ekranu: TAK":"Miganie ekranu: NIE"),amber);
        c.button(10,202,220,"DEMO");
    } else if(page==Page::Details || page==Page::Engine){
        bool engine=page==Page::Engine;
        constexpr Label labels[]={
        {"Sadza obliczona","Calculated soot"},
        {"Sadza zmierzona","Measured soot"},
        {"Temp. przed DPF","DPF inlet temp."},
        {"Temp. za DPF","DPF outlet temp."},
        {"Różnica ciśnień DPF","DPF pressure drop"},
        {"Objętość popiołu","Ash volume"},
        {"Km od wypalania","Since regen"},
        {"Czas od wypalania","Time since regen"}};
        constexpr Label motor[]={{"Temp. oleju","Oil temp."},{"Temp. przed DPF","DPF inlet temp."},
            {"Temp. dolotu","Intake air temp."},{"Napięcie zasilania","Supply voltage"},
            {"Ciśn. doładowania","Boost pressure"},{"Obciążenie silnika","Engine load"}};
        constexpr Cmd ids[]={Cmd::Oil,Cmd::Inlet,Cmd::Intake,Cmd::Battery,Cmd::Map,Cmd::Load};
        for(int i=0;i<(engine?6:8);i++) {
            if(engine && i==4){
                if(m.validTrial(Cmd::Map,now) && m.validTrial(Cmd::Baro,now)){
                    decimal(num,sizeof num,m.trials[slotOf(Cmd::Map)].result.value-m.trials[slotOf(Cmd::Baro)].result.value);
                    decimalPoint(num,english);
                    snprintf(buf,sizeof buf,"%s bar",num);
                } else strcpy(buf,"—");
            } else format(engine?ids[i]:batch[i]);
            c.pair(39+29*i,engine?motor[i].get(english):labels[i].get(english),buf);
        }
        if(engine) for(int i=0;i<2;i++){
            auto metric=i?Metric::Coolant:Metric::Rpm;
            valueText(num,sizeof num,m.data,metric,now);
            decimalPoint(num,english);
            snprintf(buf,sizeof buf,"%s %s",num,displayText(english,unit(metric)));c.pair(213+29*i,i?(english?"Coolant temp.":"Temp. płynu chł."):(english?"Engine speed":"Obroty silnika"),buf);
        }
    } else if(page==Page::Inject){
        c.mid(120,45,(english?"Corrections unverified":"Korekty do weryfikacji"),amber);
        for(int i=0;i<4;i++){
            int y=72+49*i;
            Cmd cmd=Cmd(dpf::index(Cmd::Cyl1)+i);
            format(cmd);snprintf(num,sizeof num,"Cyl. %d",i+1);
            c.text(12,y,num,muted);c.right(228,y,buf);
            c.box(12,y+23,216,6,tile);
            if(m.validTrial(cmd,now)){
                int w=m.trials[slotOf(cmd)].result.value*108/300;
                if(w>108) w=108;
                if(w< -108) w=-108;
                c.box(w<0?120+w:120,y+23,abs(w),6,w<0?blue:amber);
            }
            c.box(119,y+20,2,12,white);
        }
    } else if(page==Page::History) {
        if(stats.completed) snprintf(buf,sizeof buf,(english?"Avg. %d km / %d min":"Śr. %d km / %d min"),stats.avgKm,stats.avgSec/60);
        else strcpy(buf,(english?"No complete cycles":"Brak pełnych cykli"));
        c.mid(120,43,buf,mint);
        if(stats.rate!=-1){
            decimal(num,sizeof num,stats.rate);
            decimalPoint(num,english);
            if(stats.remaining>=0) snprintf(buf,sizeof buf,"%.16s g/100 km   ~%d km",num,stats.remaining);
            else snprintf(buf,sizeof buf,"%s g / 100 km",num);
            c.mid(120,65,buf,muted,caption);
        }
        for(unsigned i=0;i<5 && index*5+i<history.book.size();i++){
            auto &e=history.book.items[index*5+i];
            if(e.km<0) strcpy(num,"—");else snprintf(num,sizeof num,"%d",e.km);
            snprintf(buf,sizeof buf,"%s km %lu:%02lu",num,(unsigned long)e.seconds/60,(unsigned long)e.seconds%60);
            c.pair(92+34*i,displayText(english,reason(e.end)),buf);
        }
        c.roundBox(81,275,78,40,8,tile); c.mid(120,279,(english?"Next":"Dalej"),mint,caption);
        c.dots(slide(page),accent);
    } else if(page==Page::Raw) {
        c.mid(120,43,(english?"EGT + post-injection":"Alarm wg EGT i dotrysku"),amber);
        for(int i=0;i<6;i++){
            Cmd cmd=flags[6*index+i];auto &e=m.trials[slotOf(cmd)];
            if(e.cmd==cmd && m.streaming && (cmd==Cmd::Support80 || now-e.when<35000)) {
                if(english && e.result.status!=Status::Ok) {
                    auto label=displayText(true,description(e.result.status));
                    if(e.result.nrc) snprintf(buf,sizeof buf,"%s %02X",label,unsigned(e.result.nrc));
                    else snprintf(buf,sizeof buf,"%s",label);
                } else {
                    outcome(buf,sizeof buf,e);
                    decimalPoint(buf,english);
                }
            } else strcpy(buf,"—");
            c.text(10,76+i*32,command(cmd),muted);
            c.text(78,76+i*32,buf,white,small,239);
        }
        c.roundBox(81,275,78,40,8,tile); c.mid(120,279,(english?"Next":"Dalej"),mint,caption);
        c.dots(slide(page),accent);
    } else if(page==Page::Adapters){
        if(v.link==Link::Choose) for(unsigned i=0;i<v.count && i<slots;i++){
            snprintf(buf,sizeof buf,"%s %04X  %d dBm",v.choices[i].ios?"iOS":"Vgate",unsigned(v.choices[i].tag),v.choices[i].rssi);
            c.button(10,48+i*44,220,buf);
        } else c.mid(120,94,displayText(english,linkText(v.link)),white,normal);
        c.button(10,229,220,v.link==Link::Paused?(english?"Resume":"Wznów"):(english?"Forget and scan":"Zapomnij i skanuj"),amber);
    } else if(page==Page::Log){
        c.mid(120,48,displayText(english,sd),amber,normal);
        const char* note=path;
        if(!strcmp(sd,"CSV OFF")) note=english?"Enable via Wi-Fi":"Włącz w panelu Wi-Fi";
        if(!strcmp(sd,"SD folder")) note=english?"Check /DPF folder":"Sprawdź katalog /DPF";
        if(!strcmp(sd,"SD plik")) note=english?"Cannot open file":"Nie można otworzyć pliku";
        if(!strcmp(sd,"SD zapis")) note=english?"Write failed":"Zapis nie powiódł się";
        if(!strcmp(sd,"SD kontrola")) note=english?"File size mismatch":"Błąd weryfikacji pliku";
        c.mid(120,82,note,muted,caption);
        snprintf(buf,sizeof buf,"%lu",(unsigned long)rows);c.pair(109,(english?"Rows":"Wiersze"),buf);
        if(rows) snprintf(buf,sizeof buf,(english?"%lu s ago":"%lu s temu"),(unsigned long)(now-lastWrite)/1000);else strcpy(buf,"—");
        c.pair(143,(english?"Last write":"Zapis"),buf);snprintf(buf,sizeof buf,(english?"%u.%u /s":"%u,%u /s"),m.rate10/10,m.rate10%10);c.pair(177,(english?"Requests":"Zapytania"),m.streaming?buf:displayText(english,linkText(v.link)));
        c.button(10,226,220,m.streaming?(english?"Stop AUTO":"Zatrzymaj AUTO"):(english?"Resume AUTO":"Wznów AUTO"),amber);
    } else {
        c.mid(120,85,(english?"Stop readings":"Zatrzymać pomiary"),white,normal);
        c.mid(120,113,(english?"and CSV logging?":"i zapis CSV?"),white,normal);
        c.button(10,201,220,page==Page::DemoAsk?(english?"Start DEMO":"Włącz DEMO"):(english?"Start Wi-Fi":"Uruchom Wi-Fi"),amber);
    }
}
}
