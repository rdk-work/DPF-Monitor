// Składanie ramek i dekodowanie odpowiedzi adaptera.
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
    uint8_t bytes[13]{};
    unsigned length=0;
    char first[20]{};
    Result read(Cmd cmd,const char* line,unsigned n) {
        Result r;
        if (n<5 || n>19 || !(n&1)) return {Status::Length};
        if (strncmp(line,"7E8",3)) return {Status::WrongEcu};
        uint8_t frame[8]{};
        const unsigned count=(n-3)/2;
        for (unsigned i=0;i<count;++i) {
            int a=hexDigit(line[3+2*i]), b=hexDigit(line[4+2*i]);
            if (a<0 || b<0) return {Status::Format};
            frame[i]=uint8_t(a*16+b);
        }
        if (*first) {
            if (frame[0]!=0x21) return {Status::Multiple};
            if (count!=8 && count!=length-6+1) return {Status::Length};
            memcpy(bytes+6,frame+1,length-6);
            memcpy(r.raw,first,19);
            r.raw[19]='|';
            memcpy(r.raw+20,line,n);
            first[0]=0;
        } else if (frame[0]==0x10) {
            if (count!=8 || frame[1]<8 || frame[1]>sizeof bytes) return {Status::Length};
            length=frame[1];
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
            if (length!=3 || bytes[1]!=(uds(cmd)?0x22:0x01)) return {Status::WrongId};
            r.nrc=bytes[2];
            r.status=r.nrc==0x78?Status::Pending:Status::Negative;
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
    if (uds(c)) {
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

Result parse(Cmd cmd, const char* text, bool requireHeader) {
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
        if (result.status != Status::Waiting && result.status != Status::Pending)
            return {Status::Multiple};
        if (direct(cmd) && (*frames.first || !strncmp(line,"7E",2))) {
            result=frames.read(cmd,line,n);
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
        else if (local(cmd)) {
            if (strcmp(line, "OK")) return {Status::Format};
            result = {Status::Ok};
        } else {
            if (direct(cmd)) return {Status::NoHeader};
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
    return result.status == Status::Waiting ? Result{Status::Format} : result;
}

bool Elm::start(Cmd c, uint32_t now) {
    if (busy() || !*command(c)) return false;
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
            auto r = parse(active, buffer);
            reset();
            while (++i < count)
                if (bytes[i] != '\r' && bytes[i] != '\n' && bytes[i] != ' ')
                    return {Status::Multiple};
            return r;
        }
        if (!b || b > 126 || used == sizeof(buffer)-1) {
            reset();
            return {b && b <= 126 ? Status::Overflow : Status::Format};
        }
        buffer[used++] = char(b);
    }
    return {};
}
} // namespace dpf
