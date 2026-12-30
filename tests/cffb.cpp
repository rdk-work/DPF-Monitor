// Sprawdzanie dekodowania masy sadzy i odmów sterownika.
// Synthetic test frames for the CFFB decoder.
#include "core/elm.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace dpf;

int main() {
    struct Capture {
        Cmd cmd;
        const char* raw;
        Status status;
        int hundredths;
    };
    const Capture frames[] = {
        {Cmd::Calc114F, "7E8 05 62 11 4F 07 08", Status::Ok, 1800},
        {Cmd::Calc2609, "7E8 03 7F 22 31", Status::Negative, 0},
        {Cmd::Meas114E, "7E8 05 62 11 4E 03 20", Status::Ok, 800},
        {Cmd::Meas1ABE, "7E8 03 7F 22 31", Status::Negative, 0}
    };
    for (const auto& p : frames) {
        const auto r = parse(p.cmd, p.raw);
        assert(r.status == p.status);
        assert(std::strcmp(r.raw, p.raw) == 0);
        if (r.status == Status::Ok) {
            assert(r.value == p.hundredths);
            assert(r.word == p.hundredths && signed16(r.word) == p.hundredths);
            const auto other = p.cmd == Cmd::Calc114F ? Cmd::Meas114E : Cmd::Calc114F;
            assert(parse(other, p.raw).status == Status::WrongId);
        } else {
            assert(r.nrc == 0x31);
        }
    }
    std::puts("PASS: CFFB synthetic frames");
}
