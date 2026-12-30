// Weryfikacja nazw plików CSV i identyfikatora obrazu OTA.
#pragma once
#include <stddef.h>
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
    if(!name || strlen(name)!=16 || (strncmp(name,"DPF_",4) && strncmp(name,"TRP_",4) && strncmp(name,"ECU_",4) && strncmp(name,"REG_",4)) || strcmp(name+12,".csv")) return false;
    for (int i=4;i<12;++i) {
        char c=name[i];
        if(!(c>='0' && c<='9') && !(c>='A' && c<='F') && !(c>='a' && c<='f')) return false;
    }
    return true;
}
}
