// Test frames, measurements and monitor states.
// All frames, measurements, timings and names below are synthetic.
#include "core/monitor.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace dpf;
static unsigned count;
#define CHECK(test) do { ++count; if (!(test)) { std::printf("FAIL %d: %s\n",__LINE__,#test); std::exit(1); } } while (0)
static Result send(Elm& e, const char* s, uint32_t t) {
    return e.feed(reinterpret_cast<const uint8_t*>(s), std::strlen(s), t);
}
static void frames() {
    Elm e;
    const char* frame = "22 11 4e\r\n7E8 05 62 11 4E FF 9C 55 55\r\n>";
    for (size_t split=0; split < std::strlen(frame); ++split) {
        CHECK(e.start(Cmd::Meas114E, 99));
        CHECK(!e.start(Cmd::Rpm, 100));
        CHECK(e.feed(reinterpret_cast<const uint8_t*>(frame),split,101).status == Status::Waiting);
        auto r = send(e, frame+split, 105);
        CHECK(r.status == Status::Ok && r.value == -100);
        CHECK(!e.busy());
    }
    CHECK(parse(Cmd::Calc114F,"7E80562114FFF9C").value == 65436);
    CHECK(signed16(0xff9c) == -100);
    CHECK(parse(Cmd::Calc2609,"7E8056226098000").value == -32768);
    CHECK(parse(Cmd::Meas1ABE,"7E805621ABE7FFF").value == 32767);
    CHECK(parse(Cmd::Rpm,"010c\r7e804410c0fa0\r").value == 1000);
    CHECK(parse(Cmd::Coolant,"7E8 03 41 05 00").value == -40);
    auto zero = parse(Cmd::Calc114F,"7E80562114F0000");
    CHECK(zero.status == Status::Ok && zero.value == 0);
    CHECK(parse(Cmd::Calc114F,"62 11 4F 00 64").status == Status::NoHeader);
    CHECK(parse(Cmd::Calc114F,"62 11 4F 00 64",false).value == 100);
    CHECK(parse(Cmd::Calc114F,"7E9 05 62 11 4F 00 64").status == Status::WrongEcu);
    CHECK(parse(Cmd::Calc114F,"7E80562114E0064").status == Status::WrongId);
    CHECK(parse(Cmd::Calc114F,"7E80561114F0064").status == Status::WrongId);
    CHECK(parse(Cmd::Calc114F,"7E80562114F00").status == Status::Length);
    CHECK(parse(Cmd::Calc114F,"7E80462114F0064").status == Status::Length);
    CHECK(parse(Cmd::Calc114F,"7E81062114F0064").status == Status::Length);
    CHECK(parse(Cmd::Calc114F,"7E80562114F00G4").status == Status::Format);
    CHECK(parse(Cmd::Calc114F,"7E80562114F0064\r7E90562114F0177").status == Status::Multiple);
    CHECK(parse(Cmd::Rpm,"7E804410C\r7E9040FA0").status != Status::Ok);
    CHECK(parse(Cmd::Rpm,"7E8 04 41 05 08 08").status == Status::WrongId);
    CHECK(parse(Cmd::Rpm,"7E8 03 7F 22 31").status == Status::WrongId);
    CHECK(parse(Cmd::Rpm,"010C\rNO DATA").status == Status::NoData);
    CHECK(parse(Cmd::Rpm,"stopped").status == Status::Stopped);
    CHECK(parse(Cmd::Rpm,"CAN ERROR").status == Status::CanError);
    auto neg = parse(Cmd::Meas114E,"7E8 03 7F 22 31");
    CHECK(neg.status == Status::Negative && neg.nrc == 0x31);
    CHECK(parse(Cmd::Meas114E,"7E8037F2278").status == Status::Pending);
    CHECK(parse(Cmd::Meas114E,"7E8037F2278\r7E80562114E0001").value == 1);
    CHECK(parse(Cmd::Defaults,"AT D\rOK\r").status == Status::Ok);
    CHECK(parse(Cmd::Defaults,"?\r").status == Status::AdapterError);
    CHECK(parse(Cmd::Defaults,"unexpected personal text").raw[0] == 0);
    CHECK(e.start(Cmd::Rpm, 0xfffffff0));
    CHECK(e.tick(20).status == Status::Waiting);
    CHECK(e.tick(3500).status == Status::Timeout);
    CHECK(send(e,"7E804410C0FA0>",3501).status == Status::Waiting);
    CHECK(e.start(Cmd::Rpm, 4000));
    CHECK(send(e,"7E804410C0FA0>",7501).status == Status::Timeout);
    CHECK(e.start(Cmd::Rpm, 8000));
    char overflow[258];
    std::memset(overflow,'1',257); overflow[257]=0;
    CHECK(send(e,overflow,8001).status == Status::Overflow);
    CHECK(e.start(Cmd::Rpm, 8100));
    CHECK(send(e,"7E804410C0FA0>>",8101).status == Status::Multiple);
    CHECK(e.start(Cmd::Rpm, 9000));
    send(e,"7E804410",9010);
    e.reset();
    CHECK(send(e,"C0FA0>",9020).status == Status::Waiting);
}
static void guard() {
    const char* permitted[] = {"ATD","ATE0","ATL0","ATS1","ATH1","ATSP6","ATCAF1","ATSH7E0",
        "010C","0105","22114F","222609","22114E","221ABE",
        "2211B2","2210F9","2214F5","221156","22115E","221153","2210FF","221105","221100","221104","22163B","22167D","221AD4",
        "221AD3","221AC2","2211C1","221AC0","221AC9","221AC8","22115C","221ACD","229D63","2211BE","2210FB","22F40F","22105E","22F40B","22F433","0180","018B"};
    for (unsigned i=0; i<256; ++i) {
        auto c = static_cast<Cmd>(i);
        if (i<sizeof permitted/sizeof *permitted) CHECK(!std::strcmp(command(c),permitted[i]));
        else CHECK(!*command(c));
        CHECK(allowed(c,Profile::Basic,true,true) == (i<10));
        CHECK(allowed(c,Profile::Cffb,true,false) == (i<10));
        CHECK(allowed(c,Profile::Cffb,true,true) == (i<sizeof permitted/sizeof *permitted));
        CHECK(allowed(c,Profile::Cffb,false,true) == (i<10 || approved(c)));
    }
}
static void state() {
    Monitor m;
    CHECK(!m.beginVerification(0));
    m.changeProfile(Profile::Cffb);
    CHECK(!m.beginVerification(0));
    uint32_t t=10;
    for (unsigned i=0;i<initCount;++i,t+=200) {
        auto c=m.next(t);
        CHECK(index(c)==i);
        m.accept(c,parse(c,"OK"),t);
    }
    CHECK(m.elmReady && !m.beginVerification(t));
    CHECK(m.next(t+=700)==Cmd::Rpm);
    m.accept(Cmd::Rpm,parse(Cmd::Rpm,"7E804410C0000"),t);
    CHECK(!m.beginVerification(t));
    CHECK(m.next(t+=700)==Cmd::Coolant);
    m.accept(Cmd::Coolant,parse(Cmd::Coolant,"7E80341055A"),t);
    CHECK(m.data.get(Metric::Rpm).fresh(t) && !m.data.get(Metric::Rpm).value);
    CHECK(m.beginVerification(t));
    CHECK(!m.beginVerification(t));
    for (unsigned i=0;i<4;i++) {
        CHECK(m.next(t+10)==Cmd::None);
        auto c=m.next(t+=700);
        CHECK(c==didAt(i));
        m.accept(c, i==0 ? parse(c,"7E80562114F0001") : Result{Status::NoData}, t);
    }
    CHECK(!m.verifying && m.trials[0].result.value==1 && m.errors==3);
    CHECK(m.data.get(Metric::Calculated).valid == approved(Cmd::Calc114F));
    for (int i=0;i<10;i++) {
        auto c=m.next(t+=700);
        CHECK(!uds(c) || c==approvedCalculated);
    }
    CHECK(!m.data.get(Metric::Rpm).fresh(t+freshness));
    for (unsigned i=0;i<3;i++) m.data.regen.update(true,Signal::Running,t+i);
    CHECK(m.data.regen.get(t+2)==RegenState::Active);
    m.disconnect();
    CHECK(m.data.regen.get(t+3)==RegenState::Missing);
    CHECK(!m.data.get(Metric::Rpm).valid && !m.elmReady);
    m.checkSilence(t+60000);
    CHECK(m.paused && m.next(t+60001)==Cmd::None);
    m.resume();
    CHECK(m.next(t+60002)==Cmd::Defaults);
    m.simulation(true);
    for (unsigned i=0; i<3; ++i) {
        m.demoSample(true,i*500);
        CHECK(m.next(i*500)==Cmd::None);
        CHECK((m.data.regen.get(i*500)==RegenState::Active)==(i==2));
    }
    CHECK(m.data.regen.get(freshness+1000)==RegenState::Missing);
    m.simulation(false);
    CHECK(m.profile==Profile::Basic);
    CHECK(!m.data.get(Metric::Calculated).valid);
    m.demoSample(true,t);
    CHECK(!m.demo && !m.data.get(Metric::Calculated).valid);
    Regen r;
    for(int i=1;i<=5;i++) r.update(false,Signal::Running,i);
    CHECK(r.get(6)==RegenState::Unknown);
    for(int i=1;i<=3;i++) r.update(true,Signal::Running,i);
    r.update(true,Signal::Finished,4);
    CHECK(r.get(4)==RegenState::Active);
    r.update(true,Signal::Missing,5);
    CHECK(r.get(5)==RegenState::Missing);
    for(int i=6;i<=8;i++) r.update(true,Signal::Finished,i);
    CHECK(r.get(8)==RegenState::Inactive);
}
int main() {
    frames(); guard(); state();
    std::printf("PASS: %u checks, synthetic frames only\n",count);
}
