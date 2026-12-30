// Format próbek CSV i odstępy między zapisami.
#pragma once
#include "monitor.h"
#include <stdio.h>
#include <string.h>
namespace dpf {
struct Snapshot {
    uint32_t time;
    char line[512];
    bool format(const Monitor* m,uint32_t now) {
        time=now;
        int n=m?snprintf(line,sizeof line,"%lu;%lu;%s;%s",(unsigned long)now,
            (unsigned long)m->batchStart,alertName(m->alert(now)),
            m->heat(now)==Heat::Hot?"TEMP_HIGH":(m->validTrial(Cmd::Inlet,now)?"TEMP_LOW":"NA")):
            snprintf(line,sizeof line,"ms;start_ms;alarm_dpf;alarm_temp");
        for(unsigned i=initCount;i<index(Cmd::None);i++){
            Cmd c=Cmd(i);
            if(c==Cmd::Calc2609 || c==Cmd::Meas1ABE) continue;
            char s[50]={};
            if(!m) strcpy(s,command(c));
            else if(!probe(c)){
                auto& v=m->data.get(c==Cmd::Rpm?Metric::Rpm:Metric::Coolant);
                if(v.fresh(now)) snprintf(s,sizeof s,"%ld",(long)v.value);
            } else if(m->validTrial(c,now)){
                auto& r=m->trials[slotOf(c)].result;
                if(direct(c)) {
                    for(unsigned j=0;j<r.payloadSize && j<sizeof r.payload;j++)
                        snprintf(s+2*j,3,"%02X",r.payload[j]);
                } else if(fractional(dids[slotOf(c)].metric))
                    snprintf(s,sizeof s,"%.2f",r.value/100.0);
                else snprintf(s,sizeof s,"%ld",(long)r.value);
            }
            if(n<0 || size_t(n)+strlen(s)+3>sizeof line) return false;
            line[n++]=';';
            strcpy(line+n,s);
            n+=strlen(s);
        }
        line[n++]='\n';line[n]=0;
        return true;
    }
};
struct Cadence {
    bool active=false,tail=false,started=false;
    Alert last=Alert::Missing;
    uint32_t end=0,written=0;
    bool due(uint32_t now,Alert a,bool hot,int percent){
        bool red=redAlert(a)||hot;
        bool change=!started || a!=last || active!=red;
        if(active && !red){end=now;tail=true;}
        if(red || now-end>=300000) tail=false;
        active=red;last=a;started=true;
        unsigned interval=red?1000:(tail || percent>=80)?5000:15000;
        if(!change && now-written<interval) return false;
        written=now;return true;
    }
};
} // namespace dpf
