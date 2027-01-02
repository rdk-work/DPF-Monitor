// Assemble frames and decode adapter responses.
#include "elm.h"
#include <string.h>

namespace dpf {
const char* description(Status s) {
    constexpr const char* labels[] = {"Czekam", "OK", "NO DATA", "STOPPED", "CAN ERROR",
        "Błąd ELM", "Odmowa", "ECU czeka", "Timeout", "Przepełnienie", "Format",
        "Inny ECU", "Brak 7E8", "Inne ID", "Długość", "Wiele ramek", "Zerwano BLE", "Zakres"};
    return labels[unsigned(s)];
}
namespace {
int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
// Strictly bounded ISO-TP for short direct ECU probes, ATH1 / DLC off.
// ELM handles flow control. Never join replies across prompts or ECU IDs.
struct DirectFrames {
    uint8_t bytes[3+4*DtcList::capacity]{};
    unsigned received=0, seq=1;
    unsigned length=0;
    char first[20]{};
    Result read(Cmd cmd,const char* line,unsigned n,DtcList* codes) {
        Result r;
        if (n<5 || n>19 || !(n&1)) return {Status::Length};
        const bool gear=cmd==Cmd::UdsGear || cmd==Cmd::ClearGear || cmd==Cmd::ClearObdGear;
        if(!broadcast(cmd) && strncmp(line,gear?"7E9":"7E8",3)) return {Status::WrongEcu};
        uint8_t frame[8]{};
        const unsigned count=(n-3)/2;
        for (unsigned i=0;i<count;++i) {
            int a=hexDigit(line[3+2*i]), b=hexDigit(line[4+2*i]);
            if (a<0 || b<0) return {Status::Format};
            frame[i]=uint8_t(a*16+b);
        }
        if (*first) {
            if (frame[0]!=0x20+seq++) return {Status::Multiple};
            unsigned take=length-received;
            if(take>7) take=7;
            if(count!=8 && count!=take+1) return {Status::Length};
            memcpy(bytes+received,frame+1,take);
            received+=take;
            if(received<length) return {};
            memcpy(r.raw,first,19);
            r.raw[19]='|';
            memcpy(r.raw+20,line,n);
            first[0]=0;
        } else if (frame[0]==0x10) {
            if (count!=8 || frame[1]<8 || frame[1]>(moduleRead(cmd)?sizeof bytes:diagnostic(cmd)?2+2*DtcList::capacity:13)) return {Status::Length};
            length=frame[1]; received=6; seq=1;
            memcpy(bytes,frame+2,6);
            memcpy(first,line,19);
            return {};
        } else {
            length=frame[0];
            if (!length || length>7 || (count!=8 && count!=length+1)) return {Status::Length};
            memcpy(bytes,frame+1,length);
            memcpy(r.raw,line,n);
        }
        if (bytes[0]==0x7f) {
            if (length!=3 || bytes[1]!=(uds(cmd)?0x22:service(cmd))) return {Status::WrongId};
            r.nrc=bytes[2];
            r.status=r.nrc==0x78?Status::Pending:Status::Negative;
            return r;
        }
        if(clearing(cmd))
            return {length==1 && bytes[0]==0x40+service(cmd)?Status::Ok:Status::WrongId};
        if(cmd==Cmd::Mil || cmd==Cmd::CheckStopped){
            bool mil=cmd==Cmd::Mil;
            if(length!=(mil?6u:4u) || bytes[0]!=0x41 || bytes[1]!=(mil?1:12)) return {Status::WrongId};
            r.value=mil?bytes[2]:bytes[2]*256+bytes[3]; // raw quarter-RPM for the zero check
            r.status=Status::Ok;
            return r;
        }
        if(service(cmd)==2){
            constexpr unsigned ids[]={2,12,5,4};
            if(length!=(cmd<=Cmd::FreezeRpm?5u:4u) || bytes[0]!=0x42 ||
               bytes[1]!=ids[index(cmd)-index(Cmd::FreezeCode)] || bytes[2]) return {Status::WrongId};
            r.value=cmd==Cmd::FreezeCode?bytes[3]*256+bytes[4]:
                    cmd==Cmd::FreezeRpm?(bytes[3]*256+bytes[4])/4:
                    cmd==Cmd::FreezeTemp?int(bytes[3])-40:(bytes[3]*100+127)/255;
            r.status=Status::Ok;
            return r;
        }
        // UDS reportDTCByStatusMask: availability mask, then 3-byte DTC + status.
        if(moduleRead(cmd)){
            if(length<3 || (length-3)%4) return {Status::Length};
            if(bytes[0]!=0x59 || bytes[1]!=2) return {Status::WrongId};
            // Match only failed, pending or confirmed tests (UDS mask 0x0D).
            // Some ECUs include untested records even when asked to filter.
            constexpr unsigned requested=0x0D;
            if(!(bytes[2]&requested)) return {Status::Range};
            if(codes){
                codes->available=bytes[2];
                codes->count=0;
                for(unsigned off=3;off<length;off+=4){
                    const auto* p=bytes+off;
                    if(!(p[3]&bytes[2]&requested)) continue;
                    unsigned i=0;
                    while(i<codes->count && (codes->codes[i]!=p[0]*256+p[1] || codes->subtype[i]!=p[2])) ++i;
                    if(i==codes->count) ++codes->count;
                    codes->source[i]=gear?9:8;
                    codes->codes[i]=uint16_t(p[0]*256+p[1]);
                    codes->subtype[i]=p[2];
                    codes->flags[i]|=p[3];
                }
            }
            return {Status::Ok};
        }
        if(diagnostic(cmd)){
            if(bytes[0]!=(0x40+service(cmd))) return {Status::WrongId};
            if(length<2 || length!=2u+2u*bytes[1]) return {Status::Length};
            for(unsigned i=0;i<bytes[1];++i){
                auto code=uint16_t(bytes[2+2*i]*256+bytes[3+2*i]);
                if(!code) return {Status::Length};
                if(codes){
                    unsigned j=0;
                    while(j<codes->count && codes->codes[j]!=code) ++j;
                    if(j==codes->count) codes->codes[codes->count++]=code;
                }
            }

            r.status=Status::Ok;
            return r;
        }
        unsigned header=3;
        if (cmd==Cmd::DirectVW) {
            if (length<4 || bytes[0]!=0x62 || bytes[1]!=0x9d || bytes[2]!=0x63)
                return {Status::WrongId};
        } else {
            header=2;
            if (length!=(cmd==Cmd::Support80?6u:9u)) return {Status::Length};
            if (bytes[0]!=0x41 || bytes[1]!=(cmd==Cmd::Support80?0x80:0x8b))
                return {Status::WrongId};
        }
        r.payloadSize=length-header;
        memcpy(r.payload,bytes+header,r.payloadSize);
        r.status=Status::Ok;
        return r;
    }
};
Result decode(Cmd c, const char* line, unsigned size, bool requireHeader) {
    Result r;
    if (size > 19 || !size) return {Status::Length};
    for (unsigned i = 0; i < size; ++i)
        if (hexDigit(line[i]) < 0) return {Status::Format};
    // With ATH1 and DLC off the 11-bit CAN ID contributes three hex digits.
    const bool header = size % 2;
    if (header) {
        if (size < 5) return {Status::Length};
        if (strncmp(line, "7E8", 3)) return {Status::WrongEcu};
        line += 3;
        size -= 3;
    }
    uint8_t bytes[8]{};
    unsigned n = size / 2;
    if (n > sizeof(bytes)) return {Status::Length};
    for (unsigned i = 0; i < n; ++i)
        bytes[i] = uint8_t(hexDigit(line[2*i])*16 + hexDigit(line[2*i+1]));
    auto p = bytes;
    if (header) {
        // Only single ISO-TP frames. Some ELM versions expose padding to 8 bytes.
        const unsigned len = *p++;
        if (len < 2 || len > 7 || len+1 > n || (len+1 != n && n != 8))
            return {Status::Length};
        n = len;
    } else if (requireHeader) return {Status::NoHeader};
    if (n < 2) return {Status::Length};
    if (p[0] == 0x7F) {
        if (n != 3) return {Status::Length};
        if (p[1] != (uds(c) ? 0x22 : 0x01)) return {Status::WrongId};
        r.nrc = p[2];
        r.status = r.nrc == 0x78 ? Status::Pending : Status::Negative;
        return r;
    }
    if(c==Cmd::Load){
        if(n!=3 || p[0]!=0x41 || p[1]!=4) return {Status::WrongId};
        r.value=(p[2]*100+127)/255;
    } else if (uds(c)) {
        const auto& d = dids[index(c)-firstDid];
        if (n != 3u + d.bytes) return {Status::Length};
        if (p[0] != 0x62 || (p[1]*256+p[2]) != d.number) return {Status::WrongId};
        if (d.bytes == 1) {
            r.word = p[3];
            r.value = int(p[3])-(c==Cmd::Intake?40:0);
            if ((c==Cmd::Baro || c==Cmd::Map) && !p[3]) return {Status::Range};
        } else if (d.bytes == 4) {
            uint32_t raw = 0;
            for (unsigned i=0; i<4; ++i) raw = (raw<<8) | p[3+i];
            // Only the low 24 bits are documented. Do not silently drop a high byte.
            if (raw > 0xffffffu) return {Status::Range};
            r.value = int32_t(raw) / d.divisor;
        } else {
            r.word = p[3]*256 + p[4];
            int32_t raw = d.signedBE ? signed16(r.word) : int32_t(r.word);
            if (d.metric == Metric::Before || d.metric == Metric::After || d.metric==Metric::Degrees) raw -= 2731;
            if (c==Cmd::Battery) {
                if (raw<250 || raw>1000) return {Status::Range};
                r.value=2*raw;
                r.status=Status::Ok;
                return r;
            }
            if ((c==Cmd::Oil && (raw< -600 || raw>2200)) ||
                (c==Cmd::Turbo && (raw< -600 || raw>12000))) return {Status::Range};
            r.value = raw * (fractional(d.metric) ? 100 : 1) / d.divisor;
        }
    } else {
        const bool rpm = c == Cmd::Rpm;
        if (n != (rpm ? 4u : 3u)) return {Status::Length};
        if (p[0] != 0x41 || p[1] != (rpm ? 0x0C : 0x05)) return {Status::WrongId};
        r.value = rpm ? (p[2]*256+p[3])/4 : int(p[2])-40;
    }
    r.status = Status::Ok;
    return r;
}
} // namespace

static Result parseReply(Cmd cmd, const char* text, bool requireHeader,DtcList* codes,int source=-1) {
    if (!text || !*command(cmd)) return {Status::Format};
    Result result;
    bool echo = false;
    DirectFrames frames;
    while (*text) {
        const char* start = text;
        char line[48]{};
        unsigned n = 0;
        while (*text && *text != '\r' && *text != '\n') {
            char ch = *text++;
            if (ch == ' ' || ch == '\t') continue;
            if (n >= sizeof(line)-1 || ch < 32 || ch > 126) return {Status::Format};
            line[n++] = ch >= 'a' && ch <= 'z' ? ch - 32 : ch;
        }
        const unsigned length = text - start;
        if (*text) ++text;
        if (!n) continue;
        if (!*frames.first && !echo && result.status == Status::Waiting && !strcmp(line, command(cmd))) {
            echo = true;
            continue;
        }
        if(source>=0){
            if(!strcmp(line,"SEARCHING...")) continue;
            if(n>=3 && !strncmp(line,"7E",2) && hexDigit(line[2])>=8){
                if(hexDigit(line[2])!=source) continue;
            } else if(line[0]=='7') return {Status::WrongEcu};
        }
        if (result.status != Status::Waiting && result.status != Status::Pending)
            return {Status::Multiple};
        if ((moduleRead(cmd) && line[0]=='7') || ((direct(cmd) || diagnostic(cmd)) && (*frames.first || !strncmp(line,"7E",2)))) {
            result=frames.read(cmd,line,n,codes);
            if (result.status!=Status::Ok && result.status!=Status::Pending &&
                result.status!=Status::Negative && result.status!=Status::Waiting) return result;
            continue;
        }
        if (!strcmp(line, "NODATA")) result = {Status::NoData};
        else if (!strcmp(line, "STOPPED")) result = {Status::Stopped};
        else if (!strcmp(line, "CANERROR")) result = {Status::CanError};
        else if (!strcmp(line, "?") || !strcmp(line, "UNABLETOCONNECT") ||
                 !strcmp(line, "BUSERROR") || !strcmp(line, "ERROR"))
            result = {Status::AdapterError};
        else if (local(cmd) || (moduleCmd(cmd) && !moduleRead(cmd))) {
            if (strcmp(line, "OK")) return {Status::Format};
            result = {Status::Ok};
        } else {
            if (moduleRead(cmd) || direct(cmd) || diagnostic(cmd)) return {Status::NoHeader};
            result = decode(cmd, line, n, requireHeader);
            if (result.status != Status::Ok && result.status != Status::Negative &&
                result.status != Status::Pending && result.status != Status::Range &&
                result.status != Status::Length) return result;
            if (result.status == Status::Length) {
                for (unsigned i=0; i<n; ++i) if (hexDigit(line[i])<0) return result;
            }
        }
        if (length >= sizeof(result.raw)) return {Status::Length};
        memcpy(result.raw, start, length);
        result.raw[length] = 0;
    }
    if (*frames.first) return {Status::Length};
    if(source>=0 && result.status==Status::Waiting) return {};
    return result.status == Status::Waiting ? Result{Status::Format} : result;
}

Result parse(Cmd cmd,const char* text,bool requireHeader,DtcList* codes) {
    if(codes) *codes={};
    Result result;
    if(broadcast(cmd)){
        // Interleaved ISO-TP streams must be assembled separately per responder.
        for(int id=8;id<=15;++id){
            DtcList part;
            auto reply=parseReply(cmd,text,requireHeader,&part,id);
            if(reply.status==Status::Waiting) continue;
            result=reply;
            if(reply.status!=Status::Ok) break;
            if(!codes) continue;
            if(codes->count+part.count>DtcList::capacity){ result={Status::Overflow}; break; }
            for(unsigned j=0;j<part.count;++j){
                codes->source[codes->count]=id;
                codes->codes[codes->count++]=part.codes[j];
            }
        }
        if(result.status==Status::Waiting) result={Status::Format};
    } else result=parseReply(cmd,text,requireHeader,codes);
    if(codes){
        if(result.status!=Status::Ok) *codes=DtcList{};
        codes->status=result.status;
    }
    return result;
}

bool Elm::start(Cmd c, uint32_t now) {

    if (busy() || !*command(c)) return false;
    if(moduleRead(c) || diagnostic(c)) codes={};
    reset();
    active = c;
    sent = now;
    return true;
}
Result Elm::tick(uint32_t now) {
    if (busy() && now - sent >= 3500) {
        reset();
        return {Status::Timeout};
    }
    return {};
}
Result Elm::feed(const uint8_t* bytes, size_t count, uint32_t now) {
    if (!busy()) return {};
    auto elapsed = tick(now);
    if (elapsed.status != Status::Waiting) return elapsed;
    for (size_t i = 0; i < count; ++i) {
        uint8_t b = bytes[i];
        if (b == '>') {
            buffer[used] = 0;
            auto r = discarded ? Result{Status::Overflow} : parse(active,buffer,true,(diagnostic(active)||moduleRead(active))?&codes:nullptr);
            reset();
            while (++i < count)
                if (bytes[i] != '\r' && bytes[i] != '\n' && bytes[i] != ' ')
                    return {Status::Multiple};
            prompt=true;
            return r;
        }
        // Drain an oversized module reply to the prompt, never parse its prefix.
        if(diagnostic(active) && (discarded || used>=sizeof(buffer)-1)){
            discarded=true;
            continue;
        }
        if (!b || b > 126 || used >= (diagnostic(active)?sizeof(buffer)-1:256u)) {
            reset();
            return {b && b <= 126 ? Status::Overflow : Status::Format};
        }
        buffer[used++] = char(b);
    }
    return {};
}
} // namespace dpf
