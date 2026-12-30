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
struct Canvas {
    Color* frame;
    int top,bottom;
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
        mid(120,158,"CFFB",fade(480,muted),caption);
        mid(120,180+(255-rise(580,520))/32,"DPF MONITOR",fade(580,white),headline);
        mid(120,215,"2.0 TDI",fade(780,muted),caption);
        int w=rise(800,720)*96/255;
        if(w>62){box(120-w,244,w-62,1,fade(700,red));box(182,244,w-62,1,fade(700,red));}
        mid(120,235,"0.16 TEST",fade(850,white),small);
        roundBox(32,278,176,4,2,tile);
        int n=rise(120,2760)*176/255;
        if(n>4) roundBox(32,278,n,4,2,red);
        mid(120,289,t<720?"Start systemu":t<1350?"Inicjalizacja DPF":linkText(v.link),muted,caption);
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
        for(int x:{76,164}){
            box(x-1,53,2,20,edge);
            roundBox(x-21,37,42,19,4,accent);
            roundBox(x-20,38,40,17,3,rgb(24,30,42));
            mid(x,39,x==76?"EGT":"ΔP",white,caption);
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
        case 7: for(int j=0;j<3;j++){bar(2+j*2,2+j*4,11-4*j,2);bar(j*2,4+j*4,2,1);bar(13-j*2,4+j*4,2,1);}bar(7,13,2,2);break;
        case 8: for(int j=0;j<11;j++)bar(3,j+2,11-abs(5-j)*2,1);break;
        default: roundBox(a,b+3,16,10,5,tint);roundBox(a+8,b+5,6,6,3,bg);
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
    void pair(int y,const char* label,const char* value,Color color=white) {
        box(10,y+26,220,1,tile); text(10,y+3,label,muted,small,131);
        right(230,y+3,value,color);
    }
};
constexpr Page carousel[]={Page::Main,Page::Details,Page::Engine,Page::Inject,Page::History,Page::Raw};
int slide(Page page) {
    for(int i=0;i<6;i++) if(carousel[i]==page) return i;
    return -1;
}
constexpr const char* menu[]={"Dane DPF","Silnik","Wtryski","Historia","Flagi ECU","Adapter BLE","Logi SD","Wi-Fi","DEMO","Tło alarmu"};
constexpr const char* states[]={"BRAK DANYCH","NORMALNA","ZBLIŻA SIĘ","GRZANIE","WYPALANIE","WYPALANIE","PASYWNA?","PRZERWA?","RESET KM"};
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
        return {};
    }
    if(page==Page::Menu && y>=42 && y<272 && (y-42)%46<40) {
        int n=(y-42)/46*2+(x>=120);
        if(n==9) alertBg=!alertBg;
        else {
            constexpr Page destinations[]={Page::Details,Page::Engine,Page::Inject,Page::History,
                Page::Raw,Page::Adapters,Page::Log,Page::WifiAsk,Page::DemoAsk};
            open(destinations[n]);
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
    Canvas c{pixels,top,bottom};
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
        snprintf(buf,sizeof buf,"%s %s",num,unit(metric));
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
        c.text(22,6,m.demo?"DEMO":m.obdReady(now)?"OBD2":linkText(v.link),white,tiny,92);
        c.mid(120,6,"2.0 TDI",muted,tiny);
        if(m.validTrial(Cmd::Battery,now)){
            int n=(m.trials[slotOf(Cmd::Battery)].result.value+5)/10;
            snprintf(buf,sizeof buf,"%d,%d V?",n/10,n%10);
        } else strcpy(buf,"— V");
        c.right(231,6,buf,white,tiny);
        c.filter(accent,hot,pulse,now,pct);
        constexpr const char* labels[]={"BRAK DANYCH","NORMALNA PRACA","BLISKO PROGU","ROZGRZEWANIE","WYPALANIE AKTYWNE","WYPALANIE","PASYWNA?","PRZERWA?","RESET DYSTANSU"};
        const char* statusLabel=v.link==Link::Choose?"WYBIERZ BLE":v.link==Link::Paused?"DOTKNIJ, ABY WZNOWIĆ":labels[unsigned(a)];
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
        if(pct>=0 && strlen(buf)<22) strcat(buf," sadzy");
        c.mid(64,237,buf,muted,caption);
        format(Cmd::DeltaP);
        snprintf(num,sizeof num,"ΔP %.23s",buf);
        c.mid(176,237,num,muted,caption);
        c.roundBox(17,263,206,8,4,blend(base,white,2));
        if(pct>0) c.roundBox(17,263,206*pct/100,8,pct<4?0:4,accent);
        format(Cmd::RegenKm);
        c.text(17,277,"Od ost. wypalania",muted,caption);
        c.right(223,277,buf,white,caption);
        c.text(10,300,m.demo?"Wyjdź":sd,!strcmp(sd,"SD OK")?mint:amber,tiny);
        c.right(230,300,"Menu  >",white,tiny);
        if(hot && alertBg) {
            for(int x:{0,238}) c.box(x,0,2,320,accent);
            for(int y:{0,318}) c.box(0,y,240,2,accent);
        }
        c.dots(0,accent);
        return;
    }
    if(page==Page::Wifi){
        c.mid(120,18,"Wi-Fi  /  CFFB",mint,normal);
        if(*digest){
            c.mid(120,58,"Porównaj SHA-256",amber);
            for(int i=0;i<4;i++){snprintf(buf,sizeof buf,"%.16s",digest+16*i);c.mid(120,96+i*28,buf,white);}
            c.button(6,264,108,"Anuluj");c.button(124,264,108,"Zatwierdź",amber);
        } else {
            c.mid(120,54,status,amber);
            c.mid(120,94,apName,white,normal);
            c.mid(120,124,"Hasło bez spacji",muted);
            snprintf(buf,sizeof buf,"%.4s %.4s",password,strlen(password)==8?password+4:"");
            c.mid(120,146,buf,white,digits);
            c.mid(120,198,"192.168.4.1",mint,normal);
            c.button(10,264,220,"Wróć do pomiarów");
        }
        return;
    }
    const char* title=page==Page::Menu?"Menu":page==Page::DemoAsk?"DEMO":menu[unsigned(page)-unsigned(Page::Details)];
    c.text(10,7,title,white,normal);
    c.right(231,10,states[unsigned(a)],hot?white:accent);
    c.box(10,34,220,2,accent);
    c.button(5,275,70,"DPF"); c.button(165,275,70,"Menu");
    if(slide(page)>0 && page!=Page::Raw && page!=Page::History) c.dots(slide(page),accent);
    if(page==Page::Menu){
        for(int i=0;i<10;i++) c.menuTile(i,i==9?(alertBg?"Tło TAK":"Tło NIE"):menu[i],i==9?amber:accent);
        c.mid(120,286,"0.16",muted);
    } else if(page==Page::Details || page==Page::Engine){
        bool engine=page==Page::Engine;
        constexpr const char* labels[]={"Sadza obl.","Zmierzona","Przed DPF","Za DPF","Różnica","Popiół","Od reg.","Czas"};
        constexpr const char* motor[]={"Olej?","Turbina?","Dolot?","Napięcie?","MAP?","Atmosfera?"};
        for(int i=0;i<(engine?6:8);i++) {
            format(engine?Cmd(dpf::index(Cmd::Oil)+i):batch[i]); c.pair(39+29*i,engine?motor[i]:labels[i],buf);
        }
        if(engine) for(int i=0;i<2;i++){
            auto metric=i?Metric::Coolant:Metric::Rpm;
            valueText(num,sizeof num,m.data,metric,now);
            snprintf(buf,sizeof buf,"%s %s",num,unit(metric));c.pair(213+29*i,i?"Płyn":"Obroty",buf);
        }
    } else if(page==Page::Inject){
        c.mid(120,45,"Korekty do weryfikacji",amber);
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
        if(stats.completed) snprintf(buf,sizeof buf,"Śr. %d km / %d min",stats.avgKm,stats.avgSec/60);
        else strcpy(buf,"Brak pełnych cykli");
        c.mid(120,43,buf,mint);
        if(stats.rate!=-1){
            decimal(num,sizeof num,stats.rate);
            if(stats.remaining>=0) snprintf(buf,sizeof buf,"%.16s g/100 km   ~%d km",num,stats.remaining);
            else snprintf(buf,sizeof buf,"%s g / 100 km",num);
            c.mid(120,65,buf,muted,caption);
        }
        for(unsigned i=0;i<5 && index*5+i<history.book.size();i++){
            auto &e=history.book.items[index*5+i];
            if(e.km<0) strcpy(num,"—");else snprintf(num,sizeof num,"%d",e.km);
            snprintf(buf,sizeof buf,"%s km %lu:%02lu",num,(unsigned long)e.seconds/60,(unsigned long)e.seconds%60);
            c.pair(92+34*i,reason(e.end),buf);
        }
        c.roundBox(81,275,78,40,8,tile); c.mid(120,279,"Dalej",mint,caption);
        c.dots(slide(page),accent);
    } else if(page==Page::Raw) {
        c.mid(120,43,"Alarm wg EGT i dotrysku",amber);
        for(int i=0;i<6;i++){
            Cmd cmd=flags[6*index+i];auto &e=m.trials[slotOf(cmd)];
            if(e.cmd==cmd && m.streaming && (cmd==Cmd::Support80 || now-e.when<35000)) outcome(buf,sizeof buf,e);else strcpy(buf,"—");
            c.text(10,76+i*32,command(cmd),muted);
            c.text(78,76+i*32,buf,white,small,239);
        }
        c.roundBox(81,275,78,40,8,tile); c.mid(120,279,"Dalej",mint,caption);
        c.dots(slide(page),accent);
    } else if(page==Page::Adapters){
        if(v.link==Link::Choose) for(unsigned i=0;i<v.count && i<slots;i++){
            snprintf(buf,sizeof buf,"%s %04X  %d dBm",v.choices[i].ios?"iOS":"Vgate",unsigned(v.choices[i].tag),v.choices[i].rssi);
            c.button(10,48+i*44,220,buf);
        } else c.mid(120,94,linkText(v.link),white,normal);
        c.button(10,229,220,v.link==Link::Paused?"Wznów":"Zapomnij i skanuj",amber);
    } else if(page==Page::Log){
        c.mid(120,48,sd,amber,normal);c.mid(120,82,path,muted);
        snprintf(buf,sizeof buf,"%lu",(unsigned long)rows);c.pair(109,"Wiersze",buf);
        if(rows) snprintf(buf,sizeof buf,"%lu s temu",(unsigned long)(now-lastWrite)/1000);else strcpy(buf,"—");
        c.pair(143,"Zapis",buf);snprintf(buf,sizeof buf,"%u,%u /s",m.rate10/10,m.rate10%10);c.pair(177,"Zapytania",m.streaming?buf:linkText(v.link));
        c.button(10,226,220,m.streaming?"Zatrzymaj AUTO":"Wznów AUTO",amber);
    } else {
        c.mid(120,85,"Zatrzymać pomiary",white,normal);
        c.mid(120,113,"i zapis CSV?",white,normal);
        c.button(10,201,220,page==Page::DemoAsk?"Włącz DEMO":"Uruchom Wi-Fi",amber);
    }
}
}
