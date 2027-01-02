// Coordinate the Waveshare display, readings and optional SD logging.
#include <initializer_list>
#include <Arduino.h>
#include <SD.h>
#include <errno.h>
#include <SPI.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include "ble/transport.h"
#include "s3/screen.h"
#include "s3/portal.h"
#include "core/logbook.h"

RTC_NOINIT_ATTR volatile uint32_t wifiBoot;
namespace {
dpf::View view;
ui::Screen screen;
// Fallback has room for 40 LCD rows even when external RAM is unavailable.
alignas(4) uint16_t strip[board::width*40];
uint16_t* frame;
uint16_t* previous;
bool painted=false;
int swipe=0;
void render(uint32_t now) {
    const int rows=frame==strip?40:board::height;
    if(!previous) {
        for(int y=0;y<board::height;y+=rows) {
            screen.draw(frame,view,now,y,y+rows);
            board::flush(frame,y,rows);
        }
        swipe=0;
        return;
    }
    screen.draw(frame,view,now);
    constexpr int w=board::width;
    constexpr int h=board::height;
    if(swipe && painted) {
        // Ease out over two intermediate frames, with BLE running independently.
        for(int shift:{104,199}) {
            int left=swipe>0?w-shift:shift;
            auto* a=swipe>0?previous:frame;
            auto* b=swipe>0?frame:previous;
            for(int y=0;y<h;y+=40) {
                for(int j=0;j<40;j++) {
                    int i=(y+j)*w;
                    memcpy(strip+j*w,a+i+w-left,2*left);
                    memcpy(strip+j*w+left,b+i,2*(w-left));
                }
                board::flush(strip,y,40);
            }
        }
    }
    // Send only changed horizontal bands. The final swipe frame replaces the whole LCD.
    int first=-1;
    for(int y=0;y<=h;y+=8) {
        bool dirty=y<h && (!painted || swipe || memcmp(frame+y*w,previous+y*w,8*w*2));
        if(dirty && first<0) first=y;
        if(!dirty && first>=0) {
            board::flush(frame+first*w,first,y-first);
            first=-1;
        }
    }
    auto* tmp=frame;frame=previous;previous=tmp;
    painted=true;swipe=0;
}
uint32_t rendered;
Preferences memory;
dpf::Settings options;
bool wifiOnly, ready, tried, gap, memoryOK;
uint32_t attempt;
void saveJournal() {
    auto& j=screen.history.book;
    if(!memoryOK || memory.putBytes("journal",&j,sizeof j)!=sizeof j)
        Serial.println("Blad zapisu historii");
}
// The foreground loop owns the SPI bus shared by ST7789 and SD.
bool mountStorage(uint32_t speed){
    if(tried) SD.end();
    tried=true;
    attempt=millis();
    if(!SD.begin(board::sdCs,SPI,speed,"/sd",5,false)) screen.sd="Brak SD";
    else if(!panel::ensureLogDir(SD)) screen.sd="SD folder";
    else { screen.sd="SD gotowa"; return true; }
    Serial.printf("SD mount=%s\n",screen.sd);
    return false;
}
void mountCard() {
    if(ready || (tried && millis()-attempt<15000)) return;
    ready=mountStorage(4000000);
}
panel::GapNotice gapNotice;
unsigned logNumber=0;
template<size_t N> bool allocateLog(char (&path)[N],const char* prefix){
    static_assert(N>=panel::logPathSize);
    if(!panel::nextLog(SD,path,N,prefix,logNumber)) return false;
    if(memoryOK && memory.putUInt("logSeq",logNumber)!=sizeof logNumber)
        Serial.println("Log counter not saved");
    return true;
}
bool csvEnabled=false, fullRaw=false;
char rawPath[24],ecuPath[24],regPath[24];
dpf::Snapshot *history,header,sample;
dpf::Cadence cadence;
unsigned head,used;
uint32_t sampled;
constexpr unsigned capacity=300;
const char rawHeader[]="ms;start_ms;profil;zapytanie;raw;wynik;status;tryb;alarm_temp;czas_ms;max_dC;alarm_dpf\n";

// Reopen a newly created file to avoid the ESP32 cached pre-create stat.
File openLog(const char* path,bool first,size_t& previousSize){
    previousSize=0;
    if(!*path || SD.exists(path)==first) return {};
    if(first){
        auto created=SD.open(path,FILE_APPEND);
        if(!created) return {};
        created.close();
    }
    auto file=SD.open(path,FILE_APPEND);
    if(!file) return {};
    previousSize=file.size();
    if((previousSize==0)!=first){
        file.close();
        return {};
    }
    return file;
}
template<size_t N> void appendLog(char (&path)[N],const char* prefix,const char* hdr,const char* row,bool pre=false){
    if(!ready){gap=true;return;}
    bool first=!*path;
    if(first) allocateLog(path,prefix);
    size_t expected=0;
    File f=openLog(path,first,expected);
    const char* error=f?"SD zapis":"SD plik";
    auto put=[&](const char* text){
        expected+=strlen(text);
        return f.print(text)==strlen(text) && !f.getWriteError();
    };
    bool ok=f && (!first || put(hdr));
    unsigned rows=1;
    if(pre) for(unsigned i=used;ok && i>0;--i){
        auto& old=history[(head+capacity-i)%capacity];
        if(sample.time-old.time<=300000){ok=put(old.line);++rows;}
    }
    if(ok) ok=put(row);
    if(f){f.flush();ok=ok && !f.getWriteError();f.close();}
    // Check the persisted length too. Buffered writes can report success on a full volume.
    if(ok){
        error="SD kontrola";
        auto check=SD.open(path,FILE_READ);
        ok=check && check.size()==expected;
        check.close();
    }
    if(!ok){
        Serial.printf("CSV %s error=%s expected=%u errno=%d\n",path,error,unsigned(expected),errno);
        screen.sd=error;gap=true;ready=false;attempt=millis();
        *screen.path=*rawPath=*ecuPath=*regPath=0;
        return;
    }
    screen.rows+=rows;screen.lastWrite=millis();
    screen.sd=gapNotice.afterWrite(screen.lastWrite,gap,dpf::lostCsv())?"Luki SD":"SD OK";
    gap=false;
}
// Save an explicit scan even when continuous trip logging is off.
void serviceReport(){
    static uint32_t saved=0;
    static char label[22]{};
    if(view.scanning || !view.reportId){screen.archived=0;screen.report="";return;}
    if(!view.reportId || view.reportId==saved) return;
    saved=view.reportId;
    panel::lastScan.copy(view);
    const bool backup=memoryOK && memory.putBytes("lastDtc24",&panel::lastScan,sizeof panel::lastScan)==sizeof panel::lastScan;
    screen.report=backup?"SD !  Wi-Fi OK":"SD !  Wi-Fi !";
    // A previous trip log error must not suppress a requested scan report.
    for(unsigned retry=0;retry<2;retry++){
        if(!ready) ready=mountStorage(retry?1000000:4000000);
        if(!ready) continue;
        char name[panel::logPathSize]{};
        if(!allocateLog(name,"DTC")) return;
        size_t expected=0;
        File f=openLog(name,true,expected);
        bool ok=bool(f);
        if(ok){
            const bool rendered=panel::lastScan.csv([&](const char* row){
                if(!ok) return;
                expected+=strlen(row);
                ok=f.print(row)==strlen(row) && !f.getWriteError();
            });
            f.flush();
            ok=ok && rendered && !f.getWriteError();
        }
        if(f) f.close();
        File verify=SD.open(name,FILE_READ);
        ok=ok && verify && expected && verify.size()==expected;
        if(verify) verify.close();
        if(ok){
            snprintf(label,sizeof label,"%.12s",name+sizeof(panel::logDir));
            screen.archived=view.reportId;
            screen.report=label;
            return;
        }
        ready=false;
        Serial.printf("DTC %s write failed expected=%u errno=%d\n",name,unsigned(expected),errno);
        screen.sd="SD !";
        attempt=millis();
    }
}
void serviceCsv() {
    if(!csvEnabled) return;
    if(!strcmp(screen.sd,"Luki SD") && !gapNotice.active(millis())) screen.sd="SD OK";
    mountCard();
    dpf::CsvLine line;
    if(dpf::readCsv(line)){
        if(line.changed) appendLog(ecuPath,"ECU",rawHeader,line.text);
        if(fullRaw) appendLog(rawPath,"DPF",rawHeader,line.text);
    }
    auto& m=view.monitor;
    if(!m.streaming || m.demo) return;
    uint32_t now=millis();
    bool was=cadence.active;
    bool due=cadence.due(now,m.alert(now),m.heat(now)==dpf::Heat::Hot,m.percent(now));
    bool tick=(!used && history) || now-sampled>=1000;
    if(!due && !tick) return;
    if(!sample.format(&m,now)){gap=true;return;}
    if(due){
        appendLog(screen.path,"TRP",header.line,sample.line);
        bool start=!was && cadence.active;
        if(start) *regPath=0;
        if(cadence.active || cadence.tail)
            appendLog(regPath,"REG",header.line,sample.line,start);
    }
    if(tick){
        sampled=now;
        if(history) history[head]=sample;
        head=(head+1)%capacity;
        if(history && used<capacity) ++used;
    }
}
}
void setup() {
    Serial.begin(115200);
    wifiOnly=wifiBoot==0x29667011 && esp_reset_reason()==ESP_RST_SW;
    wifiBoot=0;
    board::begin();
    frame=(uint16_t*)ps_malloc(board::width*board::height*sizeof(uint16_t));
    if(!frame) frame=strip;
    else previous=(uint16_t*)ps_malloc(board::width*board::height*sizeof(uint16_t));
    board::beginTouch();
    memoryOK=memory.begin("wave11",false);
    auto& book=screen.history.book;
    if(memoryOK){
        if(memory.getBytesLength("limits")==sizeof options) memory.getBytes("limits",&options,sizeof options);
        if(!options.valid()) options={};
        if(memory.getBytesLength("journal")==sizeof book) memory.getBytes("journal",&book,sizeof book);
        if(!book.valid()) book={};
        if(book.recover()) saveJournal();
        logNumber=memory.getUInt("logSeq",0);
        screen.english=memory.getBool("english",false);
        screen.alertBg=memory.getBool("pulse",true);
    }
    Serial.println(panel::marker);
    screen.boot=millis()-260;
    if(wifiOnly) panel::begin(screen,options,memory);
    else {
        // A fresh key keeps logging off after upgrades, even with legacy RAW enabled.
        const auto mode=memoryOK?memory.getUChar("csvMode",0):0;
        csvEnabled=mode==1 || mode==2;
        fullRaw=mode==2;
        if(csvEnabled){
            history=(dpf::Snapshot*)ps_calloc(capacity,sizeof(dpf::Snapshot));
            if(!history) gap=true;
            header.format(nullptr,0);
        } else screen.sd="CSV OFF";
        dpf::startBle(true,options,true,csvEnabled);
    }
    rendered=millis();
    render(rendered);
    board::brightness(options.brightness);
    Serial.println("WS31 ready");
}
void loop() {
    if(wifiOnly) panel::loop();
    else {
        dpf::setFocus(screen.page==ui::Page::Engine?dpf::Focus::Engine:
            screen.page==ui::Page::Inject?dpf::Focus::Inject:dpf::Focus::Dashboard);
        dpf::readView(view);
        serviceReport();
        serviceCsv();
        if(screen.history.update(view.monitor,millis())) saveJournal();
    }
    board::Point pt{};
    bool down=board::touch(pt);
    uint32_t now=millis();
    auto old=screen.page;
    bool pulse=screen.alertBg, english=screen.english;
    bool released=screen.pressed;
    auto event=screen.input(view,down,pt,now);
    if(wifiOnly) {
        if(released && !screen.pressed && screen.start.y>=264 && screen.start.y<304 &&
           abs(screen.start.x-screen.last.x)<24 && abs(screen.start.y-screen.last.y)<24) {
            if(!*screen.digest) panel::key('f');
            else if(screen.start.x<115) panel::key('\b');
            else if(screen.start.x>124) panel::key('o');
        }
    } else {
        if(event.action!=dpf::Action::None && !dpf::request(event)) Serial.println("Kolejka BLE zajęta");
        if(english!=screen.english && (!memoryOK || memory.putBool("english",screen.english)!=1))
            Serial.println("Language changed for this session only");
        if(memoryOK && pulse!=screen.alertBg) memory.putBool("pulse",screen.alertBg);
        if(screen.wifiRequest && !view.scanning){
            dpf::request({dpf::Action::Cancel});
            for(int i=0;i<33;i++) {serviceCsv();delay(2);}
            if(screen.history.book.recover()) saveJournal();
            if(ready) SD.end();
            wifiBoot=0x29667011;
            ESP.restart();
        }
    }
    if(screen.page!=old && released && !screen.pressed && abs(screen.last.x-screen.start.x)>52)
        swipe=screen.last.x<screen.start.x?1:-1;
    if(screen.page!=old || now-rendered>=(screen.page==ui::Page::Boot?32u:85u)) {
        render(now);rendered=now;
    }
    delay(8);
}
