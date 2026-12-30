// Scenariusze połączenia, utraty sygnału i wznowienia odczytów.
// Run the actual BLE worker against a simulated scanner, GATT and ELM.
#include "ble/transport.h"
#include "Arduino.h"
#include "NimBLEDevice.h"
#include "Preferences.h"
using namespace dpf;
static unsigned checks;
static bool noLogging;
#define CHECK(test) do { ++checks; if (!(test)) { printf("FAIL %d at %u: %s\n",__LINE__,clockMs,#test); exit(1); } } while (0)
struct Stop {};
void vTaskDelay(uint32_t duration) {
    static unsigned step=0;
    static uint32_t since=0;
    static size_t sent=0;
    static View v;
    clockMs+=duration;
    if (clockMs>110000) { printf("timeout, step %u\n",step); exit(1); }
    if (!readView(v)) return;
    auto& m=v.monitor;
    if (hotTest) {
        static unsigned samples=0;
        CsvLine line{};
        if(noLogging){
            CHECK(!readCsv(line) && !lostCsv());
            if(clockMs>20000){
                CHECK(m.streaming && m.heat(clockMs)==Heat::Hot);
                throw Stop{};
            }
            return;
        }
        while (readCsv(line)) {
            if (strstr(line.text,";2211B2;")) {
                CHECK(strstr(line.text,";TEMP_HIGH;"));
                ++samples;
            }
        }
        if (!step && samples>=4) {
            CHECK(m.streaming && m.profile==Profile::Cffb && v.saved);
            CHECK(m.heat(clockMs)==Heat::Hot);
            clientStub.disconnect();
            step=1;
        } else if (step==1 && v.link==Link::Retry) {
            CHECK(!m.streaming && m.heat(clockMs)==Heat::Missing);
            samples=0;
            step=2;
        } else if (step==2 && samples>=2) {
            CHECK(m.streaming && !lostCsv());
            CHECK(request({Action::Cancel}));
            since=clockMs;
            step=3;
        } else if (step==3 && clockMs-since>3000) {
            CHECK(!m.streaming && m.obdReady(clockMs));
            throw Stop{};
        }
        return;
    }
    if (step==0 && v.link==Link::Choose) {
        CHECK(v.count==2 && writes.empty() && clientStub.selected.empty());
        CHECK(request({Action::Select,0,v.generation-1}));
        CHECK(request({Action::Select,1,v.generation}));
        ++step;
    } else if (step==1 && v.link==Link::NoGatt) {
        CHECK(clientStub.selected==ads.back().addr);
        CHECK(writes.empty() && nvs.empty() && !rx.handler && !vgate.handler);
        tx.write=true;
        ++step;
    } else if (step==2 && v.link==Link::Choose) {
        CHECK(request({Action::Select,1,v.generation}));
        ++step;
    } else if (step==3 && m.obdReady(clockMs)) {
        CHECK(v.fallback && !nvs.empty() && v.saved);
        CHECK(m.data.get(Metric::Rpm).value==1000 && m.data.get(Metric::Coolant).value==50);
        for (auto& s:writes) CHECK(s.substr(0,2)!="22");
        CHECK(request({Action::ProfileCffb}));
        ++step;
    } else if (step==4 && v.link==Link::Choose) {
        CHECK(v.count==2 && v.saved);
        vgate.write=true;
        CHECK(request({Action::Select,1,v.generation}));
        ++step;
    } else if (step==5 && m.obdReady(clockMs)) {
        CHECK(!v.fallback && m.profile==Profile::Cffb);
        CHECK(request({Action::Batch}));
        ++step;
    } else if (step==6 && m.trials[slotOf(Cmd::RegenTime)].cmd!=Cmd::None) {
        CHECK(m.trials[0].result.value==100 && m.trials[slotOf(Cmd::Inlet)].result.nrc==0x31);
        CHECK(!m.data.get(Metric::Calculated).valid);
        since=clockMs;
        ++step;
    } else if (step==7 && clockMs-since>4000) {
        unsigned dids=0;
        for (auto& s:writes) if (s.substr(0,2)=="22") ++dids;
        CHECK(dids==8);
        CHECK(m.trials[1].cmd==Cmd::None && m.trials[3].cmd==Cmd::None);
        CHECK(!m.verifying);
        CHECK(Serial.text.find("PROBA")!=std::string::npos);
        CHECK(Serial.text.find(ads.back().addr)==std::string::npos);
        CHECK(request({Action::Stream}));
        step=50;
    } else if (step==50 && m.streaming && m.trials[slotOf(Cmd::Cyl1)].cmd==Cmd::Cyl1) {
        CsvLine line{};
        bool got=false, vw=false, obd=false;
        if(noLogging){
            CHECK(!readCsv(line) && !lostCsv());
            if(clockMs>20000){
                CHECK(m.streaming && m.heat(clockMs)==Heat::Hot);
                throw Stop{};
            }
            return;
        }
        while (readCsv(line)) {
            CHECK(!strstr(line.text,"00:00:00"));
            if (strstr(line.text,";229D63;7E8100A629D63030144|7E82100010020555555;03014400010020 HEX;")) vw=true;
            if (strstr(line.text,";018B;7E81009418B03030000|7E821000000;03030000000000 HEX;")) obd=true;
            if (strstr(line.text,";2210FF;7E8 03 7F 22 31;")) got=true;
        }
        CHECK(got && obd && vw && !lostCsv());
        step=7;
        clientStub.disconnect();
        ads.erase(ads.begin(),ads.end()-1);
        ++step;
    } else if (step==8 && v.link==Link::Retry) {
        CHECK(!m.data.get(Metric::Rpm).valid && !m.demo);
        ++step;
    } else if (step==9 && m.obdReady(clockMs)) {
        noEcu=true;
        ++step;
    } else if (step==10 && v.link==Link::Paused) {
        CHECK(!clientStub.online && m.paused);
        sent=writes.size();
        since=clockMs;
        ++step;
    } else if (step==11 && clockMs-since>1500) {
        CHECK(writes.size()==sent);
        noEcu=false;
        CHECK(request({Action::Resume}));
        ++step;
    } else if (step==12 && m.obdReady(clockMs)) {
        CHECK(request({Action::Demo}));
        ++step;
    } else if (step==13 && m.demo) {
        CHECK(!clientStub.online);
        sent=writes.size();
        since=clockMs;
        ++step;
    } else if (step==14 && clockMs-since>3000) {
        CHECK(m.data.get(Metric::Calculated).valid && writes.size()==sent);
        CHECK(request({Action::Live}));
        ++step;
    } else if (step==15 && !m.demo) {
        CHECK(!m.data.get(Metric::Calculated).valid && m.profile==Profile::Basic);
        throw Stop{};
    }
}
int main(int argc,char**) {
    ads={{"random","00:00:00:00:00:01"},{"IOS-Vlink","00:00:00:00:00:02"},{"iCar Pro","00:00:00:00:00:03"}};
    hotTest=argc>1;
    if (hotTest) {
        ads.erase(ads.begin(),ads.end()-1);
        vgate.write=true;
    }
    noLogging=argc>2;
    if(noLogging) startBle(true,{},true);
    else startBle(hotTest,{},false,true);
    try { task(nullptr); } catch (const Stop&) {
        printf("PASS: %u checks, synthetic BLE/ELM session\n",checks);
        return 0;
    }
    return 1;
}
