// Define supported queries and conversion factors.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace dpf {
enum class Profile : uint8_t { Basic, Dpf };
enum class Cmd : uint8_t {
    Defaults, EchoOff, LinesOff, Spaces, Headers, Can11, Format, Engine,
    Rpm, Coolant, Calc114F, Calc2609, Meas114E, Meas1ABE,
    Inlet, Outlet, DeltaP, RegenKm, RegenTime, OilAsh,
    Cyl1, Cyl2, Cyl3, Cyl4, Post2, Post3, RegenRaw, RegenLevel, RegenRequest, RegenLock,
    RegenDuration, Interrupted, Inhibited, ServiceStatus, RegenStats, DirectVW, Oil, Turbo, Intake, Battery, Map, Baro, Load, Support80, Status8B, None, StoredDtc, PendingDtc,
    PermanentDtc, Mil, FreezeCode, FreezeRpm, FreezeTemp, FreezeLoad,
    UdsEngine, UdsGear, CheckStopped, ClearObd, ClearObdGear, ClearEngine, ClearGear,
    Functional, EngineTx, GearTx, End
};
constexpr unsigned index(Cmd c) { return static_cast<unsigned>(c); }
constexpr unsigned initCount = index(Cmd::Rpm);
constexpr unsigned firstDid = index(Cmd::Calc114F);
constexpr unsigned didCount = index(Cmd::None) - firstDid;
constexpr bool local(Cmd c) { return index(c) < initCount; }
constexpr bool diagnostic(Cmd c){return c>=Cmd::StoredDtc && c<=Cmd::ClearGear;}
constexpr bool broadcast(Cmd c){return c>=Cmd::StoredDtc && c<=Cmd::PermanentDtc;}
constexpr bool moduleRead(Cmd c){return c==Cmd::UdsEngine || c==Cmd::UdsGear;}
constexpr bool clearing(Cmd c){return c>=Cmd::ClearObd && c<=Cmd::ClearGear;}
constexpr bool moduleCmd(Cmd c){return c>=Cmd::Functional && c<Cmd::End;}
constexpr unsigned service(Cmd c){
    return c==Cmd::StoredDtc?3:c==Cmd::PendingDtc?7:c==Cmd::PermanentDtc?10:
           moduleRead(c)?0x19:clearing(c)?(c<=Cmd::ClearObdGear?4:0x14):
           c>=Cmd::FreezeCode && c<=Cmd::FreezeLoad?2:1;
}
constexpr bool direct(Cmd c) { return c==Cmd::DirectVW || c==Cmd::Support80 || c==Cmd::Status8B; }
constexpr bool uds(Cmd c) { return index(c)>=firstDid && index(c)<index(Cmd::Load); }
constexpr bool probe(Cmd c) { return index(c) >= firstDid && index(c) < index(Cmd::None); }
constexpr Cmd didAt(unsigned i) {
    return i < didCount ? static_cast<Cmd>(firstDid + i) : Cmd::None;
}

// The only source of outgoing bytes. No user text or arbitrary PID formatting.
constexpr const char* command(Cmd c) {
    constexpr const char* table[] = {
        "ATD", "ATE0", "ATL0", "ATS1", "ATH1", "ATSP6", "ATCAF1", "ATSH7E0",
        "010C", "0105", "22114F", "222609", "22114E", "221ABE",
        "2211B2", "2210F9", "2214F5", "221156", "22115E", "221153",
        "2210FF", "221105", "221100", "221104", "22163B", "22167D", "221AD4",
        "221AD3", "221AC2", "2211C1", "221AC0", "221AC9", "221AC8", "22115C", "221ACD", "229D63", "2211BE", "2210FB", "22F40F", "22105E", "22F40B", "22F433", "0104", "0180", "018B"
    };
    static_assert(sizeof(table)/sizeof(*table) == index(Cmd::None));
    constexpr const char* scan[]={"03","07","0A","0101","020200","020C00","020500","020400",
        "19020D","19020D","010C","04","04","14FFFFFF","14FFFFFF","ATSH7DF","ATSH7E0","ATSH7E1"};
    static_assert(sizeof(scan)/sizeof(*scan)==index(Cmd::End)-index(Cmd::StoredDtc));
    if(c>Cmd::None && c<Cmd::End) return scan[index(c)-index(Cmd::StoredDtc)];
    return index(c) < index(Cmd::None) ? table[index(c)] : "";
}

enum class Metric : uint8_t { Rpm, Coolant, Calculated, Measured, Pressure,
                              Before, After, Distance, Minutes, Ash, Correction, Raw, Degrees, Volts, Kpa, Percent, Count };
struct Did {
    uint16_t number;
    Metric metric;
    uint8_t bytes;
    bool signedBE;
    int32_t divisor;  // divisor for integral outputs, 100 for hundredths
};
// Hypotheses, provenance and observed vehicle restrictions in SOURCES.md.
constexpr Did dids[index(Cmd::Support80)-firstDid] = {
    {0x114F, Metric::Calculated, 2, false, 100},
    {0x2609, Metric::Calculated, 2, true, 100},
    {0x114E, Metric::Measured, 2, true, 100},
    {0x1ABE, Metric::Measured, 2, true, 100},
    {0x11B2, Metric::Before, 2, false, 10},
    {0x10F9, Metric::After, 2, false, 10},
    {0x14F5, Metric::Pressure, 2, true, 1},
    {0x1156, Metric::Distance, 4, false, 1000},
    {0x115E, Metric::Minutes, 4, false, 60},
    {0x1153, Metric::Ash, 2, true, 100},
    {0x10FF, Metric::Correction, 2, true, 100},
    {0x1105, Metric::Correction, 2, true, 100},
    {0x1100, Metric::Correction, 2, true, 100},
    {0x1104, Metric::Correction, 2, true, 100},
    {0x163B, Metric::Raw, 2, false, 1},
    {0x167D, Metric::Raw, 2, false, 1},
    {0x1AD4, Metric::Raw, 2, false, 1},
    {0x1AD3, Metric::Raw, 1, false, 1},
    {0x1AC2, Metric::Raw, 1, false, 1},
    {0x11C1, Metric::Raw, 1, false, 1},
    {0x1AC0, Metric::Raw, 2, false, 1},
    {0x1AC9, Metric::Raw, 1, false, 1},
    {0x1AC8, Metric::Raw, 1, false, 1},
    {0x115C, Metric::Raw, 1, false, 1},
    {0x1ACD, Metric::Raw, 1, false, 1},
    {0x9D63, Metric::Raw, 0, false, 1},
    {0x11BE, Metric::Degrees, 2, false, 10},
    {0x10FB, Metric::Degrees, 2, false, 10},
    {0xF40F, Metric::Degrees, 1, false, 1},
    {0x105E, Metric::Volts, 2, false, 1},
    {0xF40B, Metric::Kpa, 1, false, 1},
    {0xF433, Metric::Kpa, 1, false, 1},
    {0x04, Metric::Percent, 1, false, 1}

};
constexpr Cmd probes[] = {Cmd::RegenRaw, Cmd::RegenLevel, Cmd::RegenRequest,
    Cmd::RegenLock, Cmd::RegenDuration, Cmd::Interrupted, Cmd::Inhibited,
    Cmd::ServiceStatus, Cmd::RegenStats};
constexpr Cmd batch[] = {Cmd::Calc114F, Cmd::Meas114E, Cmd::Inlet, Cmd::Outlet,
                         Cmd::DeltaP, Cmd::OilAsh, Cmd::RegenKm, Cmd::RegenTime};
constexpr unsigned batchSize = sizeof(batch)/sizeof(batch[0]);
constexpr unsigned legacySize = index(Cmd::Inlet)-firstDid;
constexpr unsigned slotOf(Cmd c) { return index(c)-firstDid; }
constexpr bool fractional(Metric m) {
    return m == Metric::Volts || m == Metric::Calculated || m == Metric::Measured || m == Metric::Ash || m == Metric::Correction;
}
constexpr int32_t signed16(uint16_t word) {
    return word & 0x8000 ? int32_t(word) - 65536 : int32_t(word);
}
// Explicit choice per measurement only after validation. No fallback.
constexpr Cmd approvedCalculated = Cmd::None;
constexpr Cmd approvedMeasured = Cmd::None;
static_assert(approvedCalculated == Cmd::None || approvedCalculated == Cmd::Calc114F ||
              approvedCalculated == Cmd::Calc2609);
static_assert(approvedMeasured == Cmd::None || approvedMeasured == Cmd::Meas114E ||
              approvedMeasured == Cmd::Meas1ABE);
constexpr bool approved(Cmd c) {
    return uds(c) && (c == approvedCalculated || c == approvedMeasured);
}
constexpr bool allowed(Cmd c, Profile profile, bool verifying, bool obdReady, bool manual=false, bool confirmed=false) {
    if (diagnostic(c) || moduleCmd(c)) return manual && obdReady && (!clearing(c) || confirmed);
    return local(c) || c == Cmd::Rpm || c == Cmd::Coolant ||
        (probe(c) && profile == Profile::Dpf && obdReady && (verifying || approved(c)));
}
constexpr const char* profileName(Profile p) { return p == Profile::Dpf ? "DPF" : "OBD"; }
} // namespace dpf
