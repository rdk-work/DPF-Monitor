// Test connection loss and recovery.
// Run the actual BLE worker against a simulated scanner, GATT and ELM.
#include "ble/transport.h"
#include "core/report.h"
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
    if (clockMs>130000) { printf("timeout, step %u\n",step); exit(1); }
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
            CHECK(m.streaming && m.profile==Profile::Dpf && v.saved);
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
        CHECK(request({Action::ProfileDpf}));
        ++step;
    } else if (step==4 && v.link==Link::Choose) {
        CHECK(v.count==2 && v.saved);
        vgate.write=true;
        CHECK(request({Action::Select,1,v.generation}));
        ++step;
    } else if (step==5 && m.obdReady(clockMs)) {
        CHECK(!v.fallback && m.profile==Profile::Dpf);
        for(auto& c:writes) CHECK(c!="03" && c!="07");
        CHECK(request({Action::ReadDtc}));
        step=55;
    } else if(step==55 && v.scannedAt && !v.scanning){
        CHECK(v.faults[0].status==Status::Ok && v.faults[0].count==3 && v.faults[0].codes[1]==0x2453);
        CHECK(v.faults[1].status==Status::Ok && v.faults[1].count==0);
        unsigned scans=0;
        for(auto& c:writes) if(c=="03" || c=="07") ++scans;
        CHECK(scans==2);
        CHECK(v.faults[2].status==Status::Ok && v.faults[3].count==1 && v.faults[4].status==Status::NoData);
        CHECK(v.snapshot[1].value==0x2002);
        CHECK(request({Action::ClearDtc,0,v.reportId}));
        step=56;
    } else if(step==56 && !v.scanning && v.clearResult==Status::Range){
        for(auto& c:writes) CHECK(c!="04" && c!="14FFFFFF");
        stoppedMotor=true;
        CHECK(request({Action::ClearDtc,0,v.reportId}));
        step=57;
    } else if(step==57 && !v.scanning && v.clearResult==Status::Ok){
        stoppedMotor=false;
        unsigned clears=0;
        for(auto& c:writes) if(c=="04") ++clears;
        CHECK(clears==1 && v.faults[3].count==1);
        stoppedMotor=true;
        CHECK(request({Action::ClearDtc,2,v.reportId}));
        step=58;
    } else if(step==58 && !v.scanning && v.clearResult==Status::Ok && v.reportId==4){
        stoppedMotor=false;
        unsigned clears=0;
        for(auto& c:writes) if(c=="14FFFFFF") ++clears;
        CHECK(clears==1 && v.faults[3].count==1);
        CHECK(request({Action::Batch}));
        step=6;
    } else if (step==6 && m.trials[slotOf(Cmd::RegenTime)].cmd!=Cmd::None) {
        CHECK(m.trials[0].result.value==100 && m.trials[slotOf(Cmd::Inlet)].result.nrc==0x31);
        CHECK(!m.data.get(Metric::Calculated).valid);
        since=clockMs;
        ++step;
    } else if (step==7 && clockMs-since>4000) {
        unsigned dids=0;
        for (auto& s:writes) if (s.substr(0,2)=="22" && s!="222A26") ++dids;
        CHECK(dids==8);
        CHECK(m.trials[1].cmd==Cmd::None && m.trials[3].cmd==Cmd::None);
        CHECK(!m.verifying);
        CHECK(Serial.text.empty());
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
        rejectFlow=true;
        CHECK(request({Action::ReadDtc}));
        step=61;
    } else if(step==61 && v.link==Link::Retry){
        CHECK(!v.scanning && v.failure==Status::AdapterError && v.reportId);
        ScanReport snapshot;
        snapshot.copy(v);
        std::string csv;
        CHECK(snapshot.csv([&](const char* s){csv+=s;}));
        CHECK(csv.find(";scan_failure;")!=std::string::npos && csv.find(";uds_gear;SKIPPED;")!=std::string::npos);
        rejectFlow=false;
        step=7;
        CHECK(!clientStub.online);
        ads.erase(ads.begin(),ads.end()-1);
        ++step;
    }
    if (step==8 && v.link==Link::Retry) {
        CHECK(!m.data.get(Metric::Rpm).valid && !m.demo);
        ++step;
    } else if (step==9 && m.obdReady(clockMs)) {
        dropOnce=true;
        CHECK(request({Action::ReadDtc}));
        step=62;
    } else if(step==62 && v.link==Link::Retry){
        CHECK(v.failure==Status::Timeout && !v.scanning);
    } else if(step==62 && m.obdReady(clockMs) && !v.scanning && !v.reportId){
        step=9;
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
