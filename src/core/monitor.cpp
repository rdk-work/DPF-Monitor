// Kolejność odczytów i rozpoznawanie faz regeneracji.
#include "monitor.h"

namespace dpf {
void Regen::update(bool verified, Signal s, uint32_t now) {
    if (!verified || s == Signal::Missing) {
        previous = Signal::Missing;
        votes = 0;
        state = verified ? RegenState::Missing : RegenState::Unknown;
        return;
    }
    if (now - last >= freshness) {
        votes = 0;
        state = RegenState::Missing;
    }
    if (s != previous) votes = 0;
    previous = s;
    last = now;
    if (votes < 3) ++votes;
    if (votes == 3)
        state = s == Signal::Running ? RegenState::Active : RegenState::Inactive;
}
RegenState Regen::get(uint32_t now) const {
    return state != RegenState::Unknown && now - last >= freshness ? RegenState::Missing : state;
}
bool Monitor::obdReady(uint32_t now) const {
    return !demo && elmReady && data.get(Metric::Rpm).fresh(now) &&
           data.get(Metric::Coolant).fresh(now);
}
bool Monitor::validTrial(Cmd c,uint32_t now) const {
    if (!streaming || !obdReady(now) || !probe(c)) return false;
    const auto& e=trials[slotOf(c)];
    return e.cmd==c && e.result.status==Status::Ok && now-e.when<(fast && c==Cmd::OilAsh?150000u:25000u);
}
Heat Monitor::heat(uint32_t now) const {
    if (!validTrial(Cmd::Inlet,now)) return Heat::Missing;
    if (temp.active) return Heat::Hot;
    if (!validTrial(Cmd::Calc114F,now)) return Heat::Missing;
    return trials[slotOf(Cmd::Calc114F)].result.value>=settings.nearG10*10?Heat::Near:Heat::Normal;
}
Alert Monitor::alert(uint32_t now) const {
    if (!streaming || !obdReady(now)) return Alert::Missing;
    auto valid=[&](Cmd c){return validTrial(c,now);};
    auto value=[&](Cmd c){return trials[slotOf(c)].result.value;};
    const auto& e=episode;
    if (e.reset && now-e.notice<12000) return Alert::Reset;
    if (!valid(Cmd::Post2) || !valid(Cmd::RegenKm))
        return heat(now)==Heat::Hot?Alert::Thermal:Alert::Missing;
    if (e.running && value(Cmd::RegenKm)>0)
        return heat(now)==Heat::Hot?Alert::Burn:Alert::Warm;
    if (e.interrupted && now-e.notice<15000) return Alert::Interrupted;
    if (e.falling && value(Cmd::Post2)==0 && valid(Cmd::Meas114E) &&
        valid(Cmd::Inlet) && valid(Cmd::Outlet) &&
        value(Cmd::Inlet)>=300 && value(Cmd::Outlet)>=300) return Alert::Passive;
    if (!valid(Cmd::Calc114F) || !valid(Cmd::Inlet)) return Alert::Missing;
    return value(Cmd::Calc114F)>=settings.nearG10*10?Alert::Near:Alert::Normal;
}
void Monitor::observe(Cmd cmd,const Result& r,uint32_t now) {
    auto& e=episode;
    if (!obdReady(now)) { e={}; return; }
    if (cmd==Cmd::Meas114E)
        e.falling=r.status==Status::Ok && validTrial(cmd,now) &&
            r.value<trials[slotOf(cmd)].result.value;
    if (cmd!=Cmd::RegenKm && cmd!=Cmd::Post2 && cmd!=Cmd::Calc114F) return;
    if (e.reset && now-e.notice>=12000) e.reset=false;
    if (e.interrupted && now-e.notice>=15000) e.interrupted=false;
    if (e.running && (now-e.lastPost>=25000 || now-e.lastKm>=25000)) e={};
    if (cmd==Cmd::Calc114F) {
        if (e.running && r.status==Status::Ok && r.value>e.peakSoot) e.peakSoot=r.value;
        return;
    }
    if (r.status!=Status::Ok) { e={}; return; }
    auto other=cmd==Cmd::Post2?Cmd::RegenKm:Cmd::Post2;
    if (!validTrial(other,now)) { e={}; return; }
    auto val=[&](Cmd c){return cmd==c?r.value:trials[slotOf(c)].result.value;};
    e.lastPost=cmd==Cmd::Post2?now:trials[slotOf(Cmd::Post2)].when;
    e.lastKm=cmd==Cmd::RegenKm?now:trials[slotOf(Cmd::RegenKm)].when;
    const int soot=validTrial(Cmd::Calc114F,now)?val(Cmd::Calc114F):-1;
    if (val(Cmd::RegenKm)==0) {
        if (e.running && validTrial(Cmd::RegenKm,now) && soot>=0 && e.peakSoot-soot>=100) {
            e.reset=true;
            e.notice=now;
        }
        e.running=e.zero=e.interrupted=false;
    } else if (val(Cmd::Post2)>0) {
        if (!e.running) { e.since=now; e.peakSoot=soot; }
        e.running=true;
        e.zero=e.interrupted=e.reset=false;
    } else if (e.running && cmd==Cmd::Post2) {
        if (!e.zero) { e.zero=true; e.zeroSince=now; }
        else if (now-e.zeroSince>=25000) {
            e.running=e.zero=false;
            e.interrupted=true;
            e.notice=now;
        }
    }
}
void Monitor::cancelVerification() {
    episode={};
    temp={};
    if (streaming) {
        for (auto& trial : trials) trial = Entry{};
        extendedBatch = false;
    }
    streaming = false;
    verifying = false;
    trialStep = 0;
}
void Monitor::disconnect() {
    const bool lostSignal = data.regen.get(0) != RegenState::Unknown;
    data = Reading{};
    if (lostSignal) data.regen.update(true,Signal::Missing,0);
    cancelVerification();
    elmReady = sent = false;
    setupStep = cycle = 0;
    // Keep diagnostic history and the ECU silence timer across reconnects.
}
void Monitor::changeProfile(Profile p) {
    auto saved=settings;
    bool quick=fast;
    *this = Monitor{};
    fast=quick;
    settings=saved;
    profile = p;
}
void Monitor::simulation(bool enable) {
    // A previous explicit vehicle selection must not cross a DEMO boundary.
    changeProfile(Profile::Basic);
    demo = enable;
}
void Monitor::demoSample(bool burning, uint32_t now) {
    if (!demo) return;
    data.set(Metric::Calculated, 1793, now);
    data.set(Metric::Measured, 742, now);
    data.set(Metric::Distance, 376, now);
    data.set(Metric::Minutes, 708, now);
    data.set(Metric::Before, burning ? 604 : 94, now);
    data.set(Metric::After, burning ? 555 : 78, now);
    data.set(Metric::Pressure, 8, now);
    data.set(Metric::Ash, 22, now);
    data.regen.update(true, burning ? Signal::Running : Signal::Finished, now);
}
bool Monitor::beginVerification(uint32_t now, bool extended) {
    if (checking() || paused || profile != Profile::Cffb || !obdReady(now)) return false;
    for (auto& trial : trials) trial = Entry{};
    extendedBatch = extended;
    batchStart = now;
    batchRpm = data.get(Metric::Rpm);
    batchCoolant = data.get(Metric::Coolant);
    verifying = true;
    trialStep = 0;
    return true;
}
bool Monitor::startStream(uint32_t now) {
    if (!beginVerification(now,true)) return false;
    verifying = false;
    streaming = true;
    temp={};
    episode={};
    streamStep = 0;
    window=now;
    count=rate10=0;
    for(auto& t:asked) t=now;
    blocked = 0;
    for (auto& f : failures) f=0;
    return true;
}
// Choose the most overdue channel. Protect the two prerequisites even on slow links.
Cmd Monitor::priorityNext(uint32_t now) {
    auto age=[&](Cmd c){return now-asked[index(c)];};
    if(age(Cmd::Coolant)>=4000) return Cmd::Coolant;
    unsigned rpmLimit=focus==Focus::Engine?300u:700u;
    if(rate10 && rate10<50) rpmLimit=2000;
    if(logs[0].cmd!=Cmd::Rpm && age(Cmd::Rpm)>=rpmLimit) return Cmd::Rpm;
    if(!obdReady(now)) return age(Cmd::Rpm)>=age(Cmd::Coolant)?Cmd::Rpm:Cmd::Coolant;
    unsigned best=0;
    Cmd pick=Cmd::None;
    for(unsigned i=initCount;i<index(Cmd::None);++i) {
        Cmd c=Cmd(i);
        if(c==Cmd::Rpm && logs[0].cmd==c) continue;
        if(c==Cmd::Calc2609 || c==Cmd::Meas1ABE) continue;
        if(probe(c)){
            unsigned j=slotOf(c);
            if(blocked&(1ULL<<j)) continue;
            if(failures[j] && now-trials[j].when<30000) continue;
            if(c==Cmd::Support80 && trials[j].cmd==c) continue;
            if(c==Cmd::Status8B && (!advertises8B(trials[slotOf(Cmd::Support80)].result)
                || flag8B(trials[j].result)==Flag8B::Unsupported)) continue;
        }
        unsigned period=5000;
        if(c==Cmd::Rpm) period=focus==Focus::Engine?220:550;
        else if(c==Cmd::Coolant) period=3000;
        else if(c==Cmd::Post2 || c==Cmd::Inlet) period=550;
        else if(c==Cmd::DeltaP) period=focus==Focus::Dashboard?850:2500;
        else if(c==Cmd::Outlet) period=1300;
        else if(c==Cmd::Calc114F || c==Cmd::Meas114E || direct(c)) period=2000;
        else if(c>=Cmd::Cyl1 && c<=Cmd::Cyl4) period=focus==Focus::Inject?950:7000;
        else if(c>=Cmd::Oil && c<=Cmd::Baro) period=focus==Focus::Engine?1800:8000;
        else if(c==Cmd::OilAsh) period=60000;
        else if(c==Cmd::RegenKm || c==Cmd::RegenTime) period=9000;
        unsigned score=unsigned(uint64_t(age(c))*1000/period);
        if(probe(c) && trials[slotOf(c)].cmd!=c)
            score+=c==Cmd::RegenKm || c==Cmd::Calc114F || c==Cmd::Inlet || c==Cmd::Post2?5000:600;
        // On a slow link reserve a deadline for the channels driving the alert.
        unsigned limit=0;
        if(c==Cmd::RegenKm || c==Cmd::Meas114E) limit=10000;
        if(c==Cmd::Calc114F || c==Cmd::Inlet || c==Cmd::Post2) limit=6000;
        if(c==Cmd::OilAsh) limit=trials[slotOf(c)].cmd==c?60000:12000;
        if(limit && age(c)>=limit) score=100000+age(c)-limit;
        if(score>best){best=score;pick=c;}
    }
    return pick;
}
Cmd Monitor::streamNext(uint32_t now) {
    if(fast) return priorityNext(now);
    static_assert(didCount<=64);
    // Refresh both OBD prerequisites even if every optional read is blocked.
    constexpr Cmd plan[] = {
        Cmd::Rpm, Cmd::Coolant, Cmd::RegenKm, Cmd::Post2, Cmd::Inlet, Cmd::Calc114F,
        Cmd::Meas114E, Cmd::Outlet, Cmd::Support80, Cmd::Status8B, Cmd::DirectVW,
        Cmd::Rpm, Cmd::Coolant, Cmd::Post2, Cmd::Inlet, Cmd::Cyl1, Cmd::Cyl2, Cmd::Cyl3,
        Cmd::Cyl4, Cmd::Map, Cmd::Baro, Cmd::RegenRaw, Cmd::RegenRequest, Cmd::RegenLevel,
        Cmd::Rpm, Cmd::Coolant, Cmd::RegenKm, Cmd::Post2, Cmd::Inlet, Cmd::Calc114F,
        Cmd::Meas114E, Cmd::Outlet, Cmd::DeltaP, Cmd::Post3, Cmd::RegenLock, Cmd::RegenDuration,
        Cmd::Rpm, Cmd::Coolant, Cmd::Post2, Cmd::Inlet, Cmd::Status8B, Cmd::DirectVW,
        Cmd::RegenTime, Cmd::OilAsh, Cmd::Interrupted, Cmd::Inhibited, Cmd::ServiceStatus, Cmd::RegenStats,
        Cmd::Rpm, Cmd::Coolant, Cmd::Post2, Cmd::Inlet, Cmd::Oil, Cmd::Turbo, Cmd::Intake,
        Cmd::Battery, Cmd::Map, Cmd::Baro, Cmd::RegenKm, Cmd::Calc114F
    };
    for (;;) {
        auto c=plan[streamStep];
        streamStep=(streamStep+1)%(sizeof(plan)/sizeof(*plan));
        if (!probe(c)) return c;
        const unsigned i=slotOf(c);
        if (!obdReady(now) || (blocked & (1ULL<<i))) continue;
        if (c==Cmd::Support80 && trials[i].cmd==c) continue;
        if (c==Cmd::Status8B && (!advertises8B(trials[slotOf(Cmd::Support80)].result)
            || flag8B(trials[i].result)==Flag8B::Unsupported)) continue;
        if (failures[i] && now-trials[i].when<30000u) continue;
        return c;
    }
}
void Monitor::resume() {
    paused = false;
    watching = false;
}
void Monitor::checkSilence(uint32_t now) {
    if (!demo && watching && now - ecuTime >= 60000) {
        paused = true;
        disconnect();
    }
}
Cmd Monitor::next(uint32_t now) {
    if (paused || demo || (sent && now - lastRequest < (elmReady ? (streaming?(fast?spacing:510u):650u) : 120u)))
        return Cmd::None;
    Cmd c;
    if (!elmReady) c = static_cast<Cmd>(setupStep);
    else if (streaming) c=streamNext(now);
    else if (verifying && trialStep < (extendedBatch ? batchSize : legacySize) && obdReady(now)) {
        c = extendedBatch ? batch[trialStep] : didAt(trialStep);
        ++trialStep;
    } else {
        if (verifying) cancelVerification();
        constexpr Cmd sequence[] = {Cmd::Rpm, Cmd::Coolant, approvedCalculated, approvedMeasured};
        do {
            c = sequence[cycle++ % 4];
        } while (c == Cmd::None || (uds(c) && (profile != Profile::Cffb || !obdReady(now)
                  || (blocked & (1ULL << (index(c)-firstDid))))));
    }
    if (!allowed(c, profile, checking(), obdReady(now))) return Cmd::None;
    if(fast && streaming){
        asked[index(c)]=now;
        if(now-window>=5000){
            rate10=count*10000u/(now-window);
            count=0; window=now;
        }
        ++count;
    }
    lastRequest = now;
    sent = true;
    if (!local(c) && !watching) {
        ecuTime = now;
        watching = true;
    }
    return c;
}
void Monitor::accept(Cmd c, const Result& r, uint32_t now) {
    if (demo || paused || !*command(c) || r.status == Status::Waiting) return;
    logs[2] = logs[1];
    logs[1] = logs[0];
    logs[0] = {c, r, now};
    const bool success = r.status == Status::Ok;
    if (!success) ++errors;
    if(fast && streaming){
        if(success && spacing>100) spacing-=10;
        else if(!success && r.status!=Status::Negative)
            spacing=spacing>=400?500:spacing+100;
    }
    if (r.status != Status::Timeout && r.status != Status::Link) {
        lastAnswer = now;
        answered = true;
    }
    if (local(c)) {
        if (success && index(c) == setupStep) elmReady = ++setupStep == initCount;
        return;
    }
    if (success) ecuTime = now;
    if (probe(c)) {
        const auto i = index(c) - firstDid;
        if (streaming) {
            observe(c,r,now);
            trials[i]=logs[0];
            // Use tenths before integer display rounding. No ECU regen verdict.
            if (!obdReady(now) || now-temp.last>=25000) temp={};
            if (c==Cmd::Inlet) {
                int tenths=int(r.word)-2731;
                if (!success || !obdReady(now) || tenths<settings.low*10) temp={};
                else if (tenths>settings.high*10 || temp.active) {
                    if (!temp.active) {
                        temp.active=true;
                        temp.start=now;
                        if (validTrial(Cmd::Calc114F,now))
                            temp.initialSoot=trials[slotOf(Cmd::Calc114F)].result.value;
                    }
                    temp.last=now;
                    if (tenths>temp.peak) temp.peak=tenths;
                }
            }
            const bool temporary = r.status==Status::NoData || r.status==Status::CanError ||
                (r.status==Status::Negative && (r.nrc==0x21 || r.nrc==0x22));
            if (success) failures[i]=0;
            else if (!temporary || ++failures[i]>=3) blocked |= 1ULL<<i;
        }
        if (verifying && trialStep &&
            c == (extendedBatch ? batch[trialStep-1] : didAt(trialStep-1))) {
            trials[i] = logs[0];
            if (trialStep == (extendedBatch ? batchSize : legacySize)) cancelVerification();
        }
        if (!streaming && !success) blocked |= 1ULL << i;
        if (success && profile == Profile::Cffb && approved(c) && obdReady(now))
            data.set(dids[i].metric, r.value, now);
    } else if (success && elmReady) {
        data.set(c == Cmd::Rpm ? Metric::Rpm : Metric::Coolant, r.value, now);
    }
}
} // namespace dpf
