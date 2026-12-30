// Represent readings and adapter communication states.
#pragma once
#include "profile.h"

namespace dpf {
enum class Status : uint8_t {
    Waiting, Ok, NoData, Stopped, CanError, AdapterError, Negative, Pending,
    Timeout, Overflow, Format, WrongEcu, NoHeader, WrongId, Length, Multiple, Link, Range
};
const char* description(Status s);
struct Result {
    Status status = Status::Waiting;
    uint8_t nrc = 0;
    int32_t value = 0;    // g and litres in hundredths, other units integral
    uint16_t word = 0;
    uint8_t payload[10]{};
    uint8_t payloadSize=0;
    char raw[48] = {};    // only short diagnostic frames or recognised adapter text
};
inline bool advertises8B(const Result& mask) {
    return mask.status==Status::Ok && mask.payloadSize==4 && (mask.payload[1]&0x20);
}
enum class Flag8B { Unknown, Unsupported, Off, Running, Active, Passive };
inline Flag8B flag8B(const Result& r) {
    if (r.status!=Status::Ok || r.payloadSize!=7) return Flag8B::Unknown;
    if (!(r.payload[0]&1)) return Flag8B::Unsupported;
    if (!(r.payload[1]&1)) return Flag8B::Off;
    if (!(r.payload[0]&2)) return Flag8B::Running;
    return (r.payload[1]&2)?Flag8B::Active:Flag8B::Passive;
}
Result parse(Cmd cmd, const char* text, bool requireHeader = true);

class Elm {
    char buffer[257]{};
    unsigned used = 0;
    uint32_t sent = 0;
    Cmd active = Cmd::None;
public:
    bool busy() const { return active != Cmd::None; }
    Cmd current() const { return active; }
    void reset() { used = 0; buffer[0] = 0; active = Cmd::None; }
    bool start(Cmd cmd, uint32_t now);
    Result feed(const uint8_t* bytes, size_t count, uint32_t now);
    Result tick(uint32_t now);
};
} // namespace dpf
