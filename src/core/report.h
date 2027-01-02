#pragma once
#include "session.h"
namespace dpf {
struct ScanReport {
    uint32_t version=24;
    DtcList faults[5]{};
    Result snapshot[5]{};
    Status clearResult=Status::Waiting, failure=Status::Waiting;
    uint32_t when=0;
    void copy(const View& v){
        for(unsigned i=0;i<5;i++){ faults[i]=v.faults[i]; snapshot[i]=v.snapshot[i]; }
        clearResult=v.clearResult;
        failure=v.failure;
        when=v.scannedAt;
    }
    bool valid() const {
        if(version!=24 || failure>Status::Range || clearResult>Status::Range) return false;
        for(const auto& item:faults)
            if(item.count>DtcList::capacity || item.status>Status::Range) return false;
        for(const auto& item:snapshot) if(item.status>Status::Range) return false;
        return true;
    }
    template<class Sink> bool csv(Sink put) const {
        if(!valid()) return false;
        put("uptime_ms;service;result;rx;code;flags;nrc;value\n");
        char line[160];
        constexpr const char* labels[]={"stored","pending","permanent","uds_engine","uds_gear",
            "mil_byte","frame0_dtc","frame0_rpm","frame0_coolant_C","frame0_load_pct"};
        for(unsigned i=0;i<5;i++){
            const auto& l=faults[i];
            for(unsigned j=0;j<l.count || !j;j++){
                char code[12]{}, rx[8]{},flags[4]{};
                if(l.count){
                    unsigned c=l.codes[j];
                    snprintf(rx,sizeof rx,"7E%X",unsigned(l.source[j]));
                    if(i>=3){
                        snprintf(code,sizeof code,"0x%04X%02X",c,unsigned(l.subtype[j]));
                        snprintf(flags,sizeof flags,"%02X",unsigned(l.flags[j]));
                    } else snprintf(code,sizeof code,"%c%04X","PCBU"[c>>14],c&0x3fff);
                }
                snprintf(line,sizeof line,"%lu;%s;%s;%s;%s;%s;%02X;\n",(unsigned long)when,
                    labels[i],l.status==Status::Waiting?"SKIPPED":description(l.status),rx,code,flags,unsigned(l.nrc));
                put(line);
            }
            const auto& r=snapshot[i];
            char val[16]{};
            if(r.status==Status::Ok) snprintf(val,sizeof val,"%ld",long(r.value));
            snprintf(line,sizeof line,"%lu;%s;%s;7E8;;;%02X;%s\n",(unsigned long)when,labels[i+5],
                     r.status==Status::Waiting?"SKIPPED":description(r.status),unsigned(r.nrc),val);
            put(line);
        }
        if(clearResult!=Status::Waiting || failure!=Status::Waiting){
            snprintf(line,sizeof line,"%lu;scan_failure;%s;;;;;\n%lu;clear;%s;;;;;\n",
                (unsigned long)when,failure==Status::Waiting?"none":description(failure),
                (unsigned long)when,clearResult==Status::Waiting?"none":description(clearResult));
            put(line);
        }
        return true;
    }
};
}
