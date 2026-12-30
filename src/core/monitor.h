// Stan pomiarów, ich aktualność i obsługa alarmów.
#pragma once
#include "elm.h"
#include "settings.h"

namespace dpf {
constexpr uint32_t freshness = 9500;
struct Sample {
    int32_t value = 0;
    uint32_t time = 0;
    bool valid = false;
    bool fresh(uint32_t now) const { return valid && now - time < freshness; }
};
enum class RegenState : uint8_t { Unknown, Missing, Inactive, Active };
enum class Signal : uint8_t { Missing, Running, Finished };
class Regen {
    uint32_t last = 0;
    Signal previous = Signal::Missing;
    unsigned votes = 0;
    RegenState state = RegenState::Unknown;
public:
    void update(bool verified, Signal signal, uint32_t now);
    RegenState get(uint32_t now) const;
};
struct Reading {
    Sample fields[unsigned(Metric::Count)]{};
    Regen regen;
    const Sample& get(Metric m) const { return fields[unsigned(m)]; }
    void set(Metric m, int32_t v, uint32_t now) { fields[unsigned(m)] = {v, now, true}; }
};
struct Entry {
    Cmd cmd = Cmd::None;
    Result result;
    uint32_t when = 0;
};
enum class Heat { Missing, Normal, Near, Hot };
struct TemperatureTest {
    bool active=false;
    uint32_t start=0, last=0;
    int peak=0, initialSoot=-1;
};
enum class Alert { Missing, Normal, Near, Warm, Burn, Thermal, Passive, Interrupted, Reset };
inline bool redAlert(Alert a) {
    return a==Alert::Warm || a==Alert::Burn || a==Alert::Thermal;
}
inline uint8_t beeps(Alert previous,Alert current) {
    if (redAlert(current) && !redAlert(previous)) return 2;
    return current==Alert::Reset && previous!=current?1:0;
}
inline const char* alertName(Alert a) {
    constexpr const char* labels[]={"NA","NORMAL","NEAR","WARM?","BURN?","TEMP?","PASSIVE?","BREAK?","RESET"};
    return labels[unsigned(a)];
}
struct Episode {
    bool running=false, zero=false, falling=false, reset=false, interrupted=false;
    uint32_t since=0, zeroSince=0, notice=0, lastPost=0, lastKm=0;
    int peakSoot=-1;
};
enum class Focus { Dashboard, Engine, Inject };
struct Monitor {
    bool fast=false;
    Focus focus=Focus::Dashboard;
    unsigned rate10=0, spacing=100;
    Cmd priorityNext(uint32_t now);

    Settings settings;
    Episode episode;
    int percent(uint32_t now) const {
        if (!validTrial(Cmd::Calc114F,now)) return -1;
        int n=(trials[slotOf(Cmd::Calc114F)].result.value*10+settings.fullG10/2)/settings.fullG10;
        return n>100?100:n;
    }
    Alert alert(uint32_t now) const;
    void observe(Cmd cmd,const Result& r,uint32_t now);
    TemperatureTest temp;
    Heat heat(uint32_t now) const;
    bool validTrial(Cmd c,uint32_t now) const;
    Profile profile = Profile::Basic;
    Reading data;
    Entry logs[3]{}, trials[didCount]{};
    bool demo = false;
    bool paused = false;
    bool elmReady = false;
    bool verifying = false;
    bool answered = false;
    uint32_t lastAnswer = 0;
    unsigned errors = 0;
    bool obdReady(uint32_t now) const;
    void disconnect();
    void changeProfile(Profile p);
    void simulation(bool enable);
    void demoSample(bool burning, uint32_t now);
    bool beginVerification(uint32_t now, bool extended = false);
    uint32_t batchStart = 0;
    Sample batchRpm{}, batchCoolant{};
    bool extendedBatch = false, streaming = false;
    bool startStream(uint32_t now);
    bool checking() const { return verifying || streaming; }
    void cancelVerification();
    Cmd next(uint32_t now);
    void accept(Cmd c, const Result& r, uint32_t now);
    void checkSilence(uint32_t now);
    void resume();
private:
    uint32_t asked[index(Cmd::None)]{}, window=0;
    unsigned count=0;
    uint32_t lastRequest = 0, ecuTime = 0;
    unsigned setupStep = 0, trialStep = 0, cycle = 0;
    bool sent = false, watching = false;
    uint64_t blocked = 0;
    unsigned streamStep = 0;
    uint8_t failures[didCount]{};
    Cmd streamNext(uint32_t now);
};
} // namespace dpf
