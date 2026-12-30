// Record events and calculate statistics for complete cycles.
#pragma once
#include "monitor.h"
namespace dpf {
enum class End : uint8_t { Open, Reset, Break, Gap, Partial };
inline const char* reason(End e) {
    constexpr const char* tag[]={"W toku","Reset km","Przerwa?","Brak danych","Fragment"};
    return tag[unsigned(e)];
}
struct Cycle {
    uint32_t id=0, seconds=0;
    int km=-1, peak=-1, after=-1, maxC=-1;
    End end=End::Open;
    bool sawStart=false;
};
struct Journal {
    uint32_t count=0;
    Cycle items[20]{};
    unsigned size() const { return count>20?20:count; }
    bool recover() {
        if (!count || items[0].end!=End::Open) return false;
        items[0].end=End::Gap;
        return true;
    }
    bool valid() const {
        for (unsigned i=0;i<size();++i)
            if (items[i].id!=count-i || unsigned(items[i].end)>unsigned(End::Partial)) return false;
        return true;
    }
};
struct Trend {
    int avgKm=-1, avgSec=-1, rate=-1, remaining=-1, completed=0;
};
struct History {
    Journal book;
    uint32_t batch=0, start=0, lastPoint=0, lastSeen=0;
    int baseKm=-1, baseSoot=-1, rate=-1, remaining=-1;
    bool armed=false;
    int16_t graph[64]{};
    unsigned points=0;
    Trend stats() const {
        Trend r;
        int64_t km=0, sec=0;
        for (unsigned i=0;i<book.size();++i) {
            const Cycle& item=book.items[i];
            if (item.end!=End::Reset || item.km<=0) continue;
            km+=item.km; sec+=item.seconds; ++r.completed;
        }
        if (r.completed) { r.avgKm=km/r.completed; r.avgSec=sec/r.completed; }
        r.rate=rate; r.remaining=remaining;
        return r;
    }
    // Return true only on an event boundary. Never count an incomplete trace as a full cycle.
    bool update(const Monitor& m,uint32_t now) {
        bool dirty=false;
        if (!m.streaming || batch!=m.batchStart || !m.obdReady(now) || now-lastSeen>25000) {
            dirty=book.recover();
            armed=false; batch=m.batchStart; points=0;
            baseKm=baseSoot=rate=remaining=-1;
        }
        lastSeen=now;
        if (!m.streaming || !m.obdReady(now)) return dirty;
        auto get=[&](Cmd c) { return m.validTrial(c,now)?int(m.trials[slotOf(c)].result.value):-1; };
        const int km=get(Cmd::RegenKm), soot=get(Cmd::Calc114F), temp=get(Cmd::Inlet);
        if (temp>=0 && (!points || now-lastPoint>=10000)) {
            if (points==64) {
                for (int i=1;i<64;++i) graph[i-1]=graph[i];
                --points;
            }
            graph[points++]=temp;
            lastPoint=now;
        }
        Alert a=m.alert(now);
        bool active=(a==Alert::Burn || a==Alert::Warm);
        auto& current=book.items[0];
        if (active && (!book.count || current.end!=End::Open)) {
            for (int i=19;i>0;--i) book.items[i]=book.items[i-1];
            current=Cycle{};
            current.id=++book.count;
            current.sawStart=armed;
            start=now; dirty=true;
        }
        if (book.count && current.end==End::Open) {
            current.seconds=(now-start)/1000;
            if (km>0) current.km=km;
            if (soot>=0) current.after=soot;
            if (soot>current.peak) current.peak=soot;
            if (temp>current.maxC) current.maxC=temp;
            if (!active) {
                current.end=a==Alert::Reset?(current.sawStart?End::Reset:End::Partial):
                    a==Alert::Interrupted?End::Break:End::Gap;
                dirty=true;
            }
        }
        armed=get(Cmd::Post2)==0 && km>0 && !active;
        if (active || a==Alert::Reset || a==Alert::Interrupted || a==Alert::Thermal ||
            a==Alert::Missing || km<0 || soot<0 || km<baseKm) {
            baseKm=baseSoot=rate=remaining=-1;
        } else if (baseKm<0) {
            baseKm=km; baseSoot=soot;
        } else if (km-baseKm>=10) {
            // hundredths of g / 100 km. Simple local slope, no inference across resets.
            int delta=soot-baseSoot;
            rate=delta*100/(km-baseKm);
            int left=m.settings.fullG10*10-soot;
            remaining=(rate>0 && left>0)?int(int64_t(left)*(km-baseKm)/delta):-1;
        }
        return dirty;
    }
};
}
