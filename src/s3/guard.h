// Validate CSV filenames and OTA firmware identifiers.
#pragma once
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
namespace panel {
static constexpr char marker[]="DPF-WS29667-CFFB-APP-v1";
inline bool headerOK(const uint8_t* b,size_t n) {
    return n>=24 && b[0]==0xe9 && b[12]==9 && b[13]==0 && b[23]==1 && (b[3]>>4)==4;
}
struct MarkerCheck {
    size_t matched=0;
    bool found=false;
    bool add(const uint8_t* b,size_t n) {
        for (size_t j=0;j<n && !found;++j) {
            if (b[j]==marker[matched]) ++matched;
            else matched=b[j]==marker[0]?1:0;
            found=matched==sizeof(marker)-1;
        }
        return found;
    }
};
inline bool logFilename(const char* name) {
    if(!name || strlen(name)!=16 || (strncmp(name,"DPF_",4) && strncmp(name,"TRP_",4) && strncmp(name,"ECU_",4) && strncmp(name,"REG_",4) && strncmp(name,"DTC_",4)) || strcmp(name+12,".csv")) return false;
    for (int i=4;i<12;++i) {
        char c=name[i];
        if(!(c>='0' && c<='9') && !(c>='A' && c<='F') && !(c>='a' && c<='f')) return false;
    }
    return true;
}
constexpr char logDir[]="/DPF";
constexpr size_t logPathSize=sizeof("/DPF/TRP_12345678.csv");
// One sequence across file types, independent of the wall clock.
constexpr unsigned maxLogNumber=99999999;
template<class Card> bool nextLog(Card& card,char* path,size_t size,const char* prefix,unsigned& serial){
    while(serial<maxLogNumber){
        ++serial;
        snprintf(path,size,"%s/%s_%08u.csv",logDir,prefix,serial);
        if(!card.exists(path)) return true;
    }
    path[0]=0;
    return false;
}
struct GapNotice {
    unsigned previousLost=0;
    uint32_t since=0;
    bool visible=false;
    bool afterWrite(uint32_t now,bool gap,unsigned lost){
        if(gap || lost!=previousLost){since=now;visible=true;}
        previousLost=lost;
        return active(now);
    }
    bool active(uint32_t now){
        if(now-since>=10000) visible=false;
        return visible;
    }
};
template<class Card> bool ensureLogDir(Card& card){
    if(!card.exists(logDir) && !card.mkdir(logDir)) return false;
    auto dir=card.open(logDir);
    return dir && dir.isDirectory();
}
// Downloads accept only a legacy basename or a basename inside DPF.
inline bool logDownload(const char* name,size_t length){
    if(!name || strlen(name)!=length) return false;
    if(length==20 && !strncmp(name,"DPF/",4)) name+=4;
    return logFilename(name);
}
}
