// Serve logs, settings and updates over HTTP.
#pragma once
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include "screen.h"
#include "core/report.h"
#include "guard.h"
#include "portal_page.h"
namespace panel {
static WebServer web(80);
static char ssid[24], pass[9], token[17], hashText[65];

static const char* message="Panel na postoju";
static bool card=false, approved=false, writing=false;
static MarkerCheck image;
static size_t received=0;
static uint32_t touched=0;
static const esp_partition_t* target=nullptr;
static esp_ota_handle_t ota;
static mbedtls_sha256_context sha;
static dpf::Settings* cfg;
static ui::Screen* screen;
static Preferences* nv;
static bool hostOK() {
    return web.hostHeader()=="192.168.4.1" || web.hostHeader()=="192.168.4.1:80";
}
static bool allowed() {
    return hostOK() && web.header("X-DPF")==token && *token;
}
static void reply(int status,const char* pl,const char* en) {
    web.send(status,"text/plain; charset=utf-8",screen->english?en:pl);
}
static bool appSlot(const esp_partition_t* p) {
    return p && p->type==ESP_PARTITION_TYPE_APP &&
        p->subtype>=ESP_PARTITION_SUBTYPE_APP_OTA_0 && p->subtype<ESP_PARTITION_SUBTYPE_APP_OTA_MAX;
}
static void abortUpload() {
    if (writing) { esp_ota_abort(ota); mbedtls_sha256_free(&sha); }
    writing=false; approved=false; hashText[0]=0;
}
static void upload() {
    auto& u=web.upload();
    if (!allowed() || !target || approved) return;
    if (u.status==UPLOAD_FILE_START) {
        abortUpload();
        received=0; image={};
        if (!u.filename.endsWith(".bin")) return;
        writing=esp_ota_begin(target,OTA_SIZE_UNKNOWN,&ota)==ESP_OK;
        if (!writing) return;
        mbedtls_sha256_init(&sha);
        mbedtls_sha256_starts_ret(&sha,0);
    } else if (writing && u.status==UPLOAD_FILE_WRITE) {
        if ((!received && !headerOK(u.buf,u.currentSize))
             || received+u.currentSize>target->size) { abortUpload(); return; }
        image.add(u.buf,u.currentSize);
        if (esp_ota_write(ota,u.buf,u.currentSize)!=ESP_OK ||
            mbedtls_sha256_update_ret(&sha,u.buf,u.currentSize)!=0) { abortUpload(); return; }
        received+=u.currentSize;
    } else if (writing && u.status==UPLOAD_FILE_END) {
        if (!image.found || received!=u.totalSize || received<65536) { abortUpload(); return; }
        uint8_t digest[32];
        int err=mbedtls_sha256_finish_ret(&sha,digest);
        mbedtls_sha256_free(&sha);
        writing=false;
        if (esp_ota_end(ota)!=ESP_OK || err) return;
        for (int i=0;i<32;++i) snprintf(hashText+i*2,3,"%02x",unsigned(digest[i]));
        approved=true; // Staged only. The physical O key authorizes boot.
    } else if (u.status==UPLOAD_FILE_ABORTED) abortUpload();
    touched=millis();
}
static dpf::ScanReport lastScan;
static bool haveScan=false;
static bool logName(const String& name) { return name.length()==16 && logFilename(name.c_str()); }
static void logs() {
    web.sendHeader("Cache-Control","no-store");
    if (!allowed()) return reply(403,"Brak dostępu","Access denied");
    size_t reportSize=0;
    if(haveScan) lastScan.csv([&](const char* row){reportSize+=strlen(row);});
    String latest=String("DTC_LAST.csv;")+String(reportSize)+";0\n";
    if(!card && haveScan) return web.send(200,"text/plain",latest);
    if (!card) return reply(503,"Brak karty SD","No SD card");
    auto dir=SD.open("/");
    if(!dir && haveScan) return web.send(200,"text/plain",latest);
    if(!dir) return reply(500,"Błąd SD","SD error");
    web.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web.send(200,"text/plain","");
    if(haveScan) web.sendContent(latest);
    unsigned high=nv->getUInt("logSeq",0);
    auto listLogs=[high](File& folder,const char* prefix){
        while(auto entry=folder.openNextFile()){
            String name=entry.name();
            if(!entry.isDirectory() && entry.size()>0 && logName(name)){
                const char* digits=name.c_str()+4;
                unsigned id=(*prefix && strspn(digits,"0123456789")==8)?strtoul(digits,nullptr,10):0;
                web.sendContent(String(prefix)+name+";"+String(entry.size())+";"+String(id<=high?id:0)+"\n");
            }
            entry.close();
        }
    };
    if(SD.exists(logDir)){
        auto folder=SD.open(logDir);
        if(folder && folder.isDirectory()) listLogs(folder,"DPF/");
    }
    listLogs(dir,"");
    dir.close(); web.sendContent("");
}
static void file() {
    web.sendHeader("Cache-Control","no-store");
    String name=web.arg("name");
    if(allowed() && haveScan && name=="DTC_LAST.csv"){
        web.setContentLength(CONTENT_LENGTH_UNKNOWN);
        web.send(200,"text/csv","");
        lastScan.csv([](const char* row){web.sendContent(row);});
        web.sendContent("");
        return;
    }
    if (!allowed() || !card || !logDownload(name.c_str(),name.length())) return reply(403,"Brak pliku","File not found");
    auto f=SD.open("/"+name,FILE_READ);
    if (!f || f.isDirectory()) return reply(404,"Brak pliku","File not found");
    web.streamFile(f,"text/csv"); f.close();
}
static void info() {
    if (!hostOK()) return reply(403,"Adres","Invalid address");
    String json="{\"token\":\""; json+=token;
    json+="\",\"ota\":"; json+=target?"true":"false";
    json+=",\"english\":"; json+=screen->english?"true":"false";
    char line[180];
    snprintf(line,sizeof line,",\"values\":[%d,%d,%d,%d,%d,%d,%d],\"events\":[",
        cfg->nearG10,cfg->fullG10,cfg->high,cfg->low,cfg->brightness,cfg->audio,nv->getUChar("csvMode",0));
    json+=line;
    auto& b=screen->history.book;
    for (unsigned i=0;i<b.size();++i) {
        const auto& e=b.items[i];
        snprintf(line,sizeof line,"%s[%lu,\"%s\",%d,%lu,%d,%d,%d]",i?",":"",
            (unsigned long)e.id,dpf::reason(e.end),e.km,(unsigned long)e.seconds,e.peak,e.after,e.maxC);
        json+=line;
    }
    json+="]}";
    web.sendHeader("Cache-Control","no-store"); web.send(200,"application/json",json);
}
static void settings() {
    if(!allowed()) return reply(403,"Sesja wygasła","Session expired");
    int n[7];
    for(int j=0;j<7;++j) {
        String v=web.arg(String(j));
        if(!v.length() || v.length()>4) return reply(400,"Błędna liczba","Invalid number");
        for(unsigned i=0;i<v.length();++i) if(!isdigit(v[i])) return reply(400,"Błędna liczba","Invalid number");
        n[j]=v.toInt();
    }
    dpf::Settings next{n[0],n[1],n[2],n[3],n[4],n[5]};
    if (n[6]>2 || !next.valid()) return reply(400,"Sprawdź zakresy i kolejność progów","Check ranges and threshold order");
    if (nv->putBytes("limits",&next,sizeof next)!=sizeof next) return reply(500,"Błąd zapisu","Save failed");
    if(nv->putUChar("csvMode",n[6])!=1) return reply(500,"Błąd zapisu trybu CSV","Failed to save CSV mode");
    *cfg=next;
    reply(200,"Zapisano. Wróć do pomiarów przyciskiem na ekranie.","Saved. Tap Resume readings on the device.");
}
// Never replace an unrelated launcher or another application.
static bool replaceable(const esp_partition_t* slot) {
    uint8_t block[512];
    MarkerCheck owner;
    bool blank=true;
    for (size_t offset=0;offset<slot->size;offset+=sizeof block) {
        if (esp_partition_read(slot,offset,block,sizeof block)!=ESP_OK) return false;
        if (offset==0 && block[0]!=0xff && !headerOK(block,sizeof block)) return false;
        if (blank) for (auto v:block) if(v!=255) { blank=false;break; }
        if (owner.add(block,sizeof block)) return true;
        if ((offset&65535)==0) delay(1);
    }
    return blank;
}
static void begin(ui::Screen& s,dpf::Settings& options,Preferences& prefs) {
    screen=&s; cfg=&options; nv=&prefs; s.open(ui::Page::Wifi);
    
    haveScan=prefs.getBytesLength("lastDtc24")==sizeof lastScan &&
             prefs.getBytes("lastDtc24",&lastScan,sizeof lastScan)==sizeof lastScan && lastScan.valid();
    card=SD.begin(board::sdCs,SPI,4000000,"/sd",5,false);
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    snprintf(ssid,sizeof ssid,"DPF-%04X",unsigned((ESP.getEfuseMac()>>32)&65535));
    uint32_t pin=prefs.getUInt("wifiPin",0);
    if(pin<10000000 || pin>99999999) {
        pin=10000000u+esp_random()%90000000u;
        if(prefs.putUInt("wifiPin",pin)!=sizeof pin) Serial.println("WS15 WiFi PIN temporary");
    }
    snprintf(pass,sizeof pass,"%08lu",(unsigned long)pin);
    snprintf(token,sizeof token,"%08lX%08lX",(unsigned long)esp_random(),(unsigned long)esp_random());
    s.apName=ssid; s.password=pass; s.digest=hashText;
    touched=millis();
    if(!WiFi.softAP(ssid,pass,6,0,1)) {message="Błąd Wi-Fi. Wróć"; return;}
    const auto* running=esp_ota_get_running_partition();
    const auto* slot=esp_ota_get_next_update_partition(nullptr);
    if (appSlot(running) && appSlot(slot) && slot->address!=running->address &&
        slot->size>=0x100000 && esp_ota_get_boot_partition()==running && replaceable(slot)) target=slot;
    static const char* headers[]={"X-DPF"};
    web.collectHeaders(headers,1);
    web.on("/",HTTP_GET,[](){
        if (!hostOK()) return reply(403,"Adres","Invalid address");
        web.sendHeader("X-Frame-Options","DENY");
        web.sendHeader("Cache-Control","no-store");
        web.send_P(200,"text/html; charset=utf-8",site);
    });
    web.on("/info",HTTP_GET,info);
    web.on("/logs",HTTP_GET,logs);
    web.on("/file",HTTP_GET,file);
    web.on("/language",HTTP_POST,[](){
        if(!allowed()) return reply(403,"Sesja wygasła","Session expired");
        const auto lang=web.arg("lang");
        if(lang!="pl" && lang!="en") return reply(400,"Błędny język","Invalid language");
        bool english=lang=="en";
        if(screen->english!=english && nv->putBool("english",english)!=1)
            return reply(500,"Błąd zapisu","Save failed");
        screen->english=english;
        web.send(204);
    });
    web.on("/settings",HTTP_POST,settings);
    web.on("/ota",HTTP_POST,[](){
        if (!allowed()) return reply(403,"Odmowa","Denied");
        if (!approved) { abortUpload(); return reply(400,"Odrzucono obraz lub brak partycji OTA","Invalid image or missing OTA partition"); }
        reply(200,"Porównaj SHA-256 na urządzeniu z sumą z wydania. Zatwierdź lub anuluj dotykiem.","Compare SHA-256 on the device with the release checksum. Tap Confirm or Cancel.");
    },upload);
    web.begin();
}
static void loop() {
    web.handleClient();
    if (WiFi.softAPgetStationNum() && !approved) touched=millis();
    if (millis()-touched>600000) ESP.restart();
    screen->status=message;
}
static void key(char k) {
    if (k=='f' && !approved) ESP.restart();
    if (!approved) return;
    if (k=='\b') { abortUpload(); message="Anulowano"; }
    else if (k=='o') {
        if (esp_ota_set_boot_partition(target)==ESP_OK) ESP.restart();
        abortUpload(); message="Błąd OTA";
    }
}
}
