// Track the connection and format readings.
#pragma once
#include "monitor.h"
#include <stdio.h>

namespace dpf {
enum class Link : uint8_t { Searching, Choose, Connecting, Connected, Retry, NoGatt, Paused, Demo };
enum class Action : uint8_t { None, Select, Scan, ProfileObd, ProfileDpf, Verify, Batch, Stream, Cancel, Resume, Demo, Live, ReadDtc, ClearDtc };
struct Event {
    Action action = Action::None;
    unsigned selection = 0;
    uint32_t generation = 0;
};
constexpr unsigned slots = 4;
struct Candidate {
    bool ios = true;
    int rssi = 0;
    uint16_t tag = 0;
};
inline const char* faultState(const DtcList& list,unsigned i,bool en){
    unsigned mask=list.available, flags=list.flags[i]&mask;

    if(flags&1) return en?"Active":"Aktywny";
    if((flags&8) && (mask&0x41)==0x41 && !(flags&0x40) && !(flags&0x10))
        return en?"Intermittent":"Sporadyczny";
    if(flags&8) return en?"Confirmed":"Potwierdzony";
    if(flags&4) return en?"Pending":"Oczekujący";
    return en?"Unknown":"Nieznany";
}
struct View {
    Monitor monitor;
    DtcList faults[5]{}; // stored, pending, permanent, UDS 7E0 and 7E1
    Result snapshot[5]{}; // MIL, frame 0 code, RPM, coolant, load
    Status clearResult=Status::Waiting;
    Status failure=Status::Waiting;
    uint32_t reportId=0, scannedAt=0;
    bool scanning=false;
    Link link = Link::Searching;
    Candidate choices[slots]{};
    unsigned count = 0;
    uint32_t generation = 0;
    bool fallback = false, saved = false;
};
// Clearing is always physical. Only offer it for a responding ECU with codes.
inline bool clearable(const View& v,unsigned target){
    if(target>=4 || v.scanning || !v.reportId || v.failure!=Status::Waiting) return false;
    if(target>=2) return v.faults[target+1].status==Status::Ok && v.faults[target+1].count;
    for(unsigned i=0;i<2;++i){
        const auto& list=v.faults[i];
        for(unsigned j=0;j<list.count;++j) if(list.source[j]==8+target) return true;
    }
    return false;
}
inline const char* linkText(Link l) {
    constexpr const char* names[] = {"Szukam", "Wybierz BLE", "Łączę", "Połączono",
        "Ponawiam", "Błąd GATT", "Pauza", "Wył."};
    return names[unsigned(l)];
}
inline void decimal(char* dest, size_t cap, int32_t n) {
    const unsigned a = n < 0 ? unsigned(-int64_t(n)) : unsigned(n);
    snprintf(dest, cap, "%s%u,%02u", n < 0 ? "-" : "", a/100, a%100);
}
inline const char* unit(Metric m) {
    constexpr const char* units[] = {"obr/min", "°C", "g", "g", "hPa", "°C", "°C", "km", "min", "l", "mg/skok", "RAW", "°C", "V", "kPa", "%"};
    return units[unsigned(m)];
}
inline void valueText(char* dest, size_t cap, const Reading& data, Metric m, uint32_t now) {
    auto& s = data.get(m);
    if (!s.fresh(now)) snprintf(dest,cap,"—");
    else if (fractional(m))
        decimal(dest,cap,s.value);
    else snprintf(dest,cap,"%ld",long(s.value));
}
inline void outcome(char* dest, size_t cap, const Entry& entry) {
    auto& r = entry.result;
    if (r.nrc) snprintf(dest,cap,"%s %02X",description(r.status),unsigned(r.nrc));
    else if (r.status != Status::Ok || local(entry.cmd))
        snprintf(dest,cap,"%s",description(r.status));
    else if (direct(entry.cmd)) {
        char hex[21]{};
        for (unsigned i=0;i<r.payloadSize && i<sizeof r.payload;++i)
            snprintf(hex+2*i,3,"%02X",unsigned(r.payload[i]));
        snprintf(dest,cap,"%s HEX",hex);
    } else if (entry.cmd==Cmd::Load) snprintf(dest,cap,"%ld %%",long(r.value));
    else if (uds(entry.cmd)) {
        char number[16], other[16];
        const auto metric = dids[slotOf(entry.cmd)].metric;
        if (fractional(metric)) decimal(number,sizeof number,r.value);
        else snprintf(number,sizeof number,"%ld",long(r.value));
        if (entry.cmd == Cmd::Calc114F) {
            decimal(other,sizeof other,signed16(r.word));
            snprintf(dest,cap,"U %s / S %s g",number,other);
        } else snprintf(dest,cap,"%s %s",number,unit(metric));
    } else snprintf(dest,cap,"%ld %s",long(r.value),unit(entry.cmd == Cmd::Rpm ? Metric::Rpm : Metric::Coolant));
}
} // namespace dpf
