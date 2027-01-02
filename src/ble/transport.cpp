// Find the adapter, manage ELM sessions and reconnect.
#include "transport.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <atomic>
#include <strings.h>

namespace dpf {
namespace {
constexpr char vgateService[] = "e7810a71-73ae-499d-8c15-faa9aef0c3f2";
constexpr char vgateChannel[] = "bef8d6c9-9c21-4c9e-b632-bd58c1009f9f";
QueueHandle_t actions, views, packets, csv;
std::atomic<unsigned> lost{0};
struct Packet { uint8_t data[256]; uint16_t size; uint32_t token; };
std::atomic<uint32_t> receiving{0};
std::atomic<bool> overrun{false};
std::atomic<NimBLERemoteCharacteristic*> channel{nullptr};

void notification(NimBLERemoteCharacteristic* from, uint8_t* bytes, size_t length, bool) {
    const auto tag = receiving.load();
    if (!tag || from != channel.load() || !length) return;
    Packet p;
    while(length){
        const auto n=length>sizeof p.data?sizeof p.data:length;
        p.token = tag;
        p.size = n;
        memcpy(p.data, bytes, n);
        if (xQueueSend(packets, &p, 0) != pdTRUE){ overrun=true; return; }
        length-=n;
        bytes+=n;
    }
}

struct Peer {
    char address[18]{};
    uint8_t type = 0;
    bool same(const Peer& p) const {
        return type == p.type && !memcmp(address,p.address,sizeof address);
    }
};
bool automatic=false;
Settings bootSettings;
bool fastBoot=false, loggingOn=false;
std::atomic<Focus> focus{Focus::Dashboard};
class Session {
    bool autoWanted=false;
    View view;
    Monitor& monitor = view.monitor;
    Peer peers[slots]{}, selected, saved;
    Preferences prefs;
    NimBLEClient* client = nullptr;
    NimBLERemoteCharacteristic* writer = nullptr;
    Elm elm;
    uint32_t retryAt = 0, backoff = 1000, token = 0, lastPublish = 0, demoTime = 0;
    bool storage = false;
    bool isUp() const { return client && client->isConnected(); }
    void publish() {
        xQueueOverwrite(views, &view);
        lastPublish = millis();
    }
    Cmd scanCmd=Cmd::None;
    uint32_t reportSerial=0;
    unsigned step=0, target=0;
    bool authorized=false;
    static constexpr Cmd sequence[]={
        Cmd::Mil, Cmd::Functional, Cmd::StoredDtc, Cmd::PendingDtc, Cmd::PermanentDtc,
        Cmd::EngineTx, Cmd::FreezeCode, Cmd::FreezeRpm, Cmd::FreezeTemp, Cmd::FreezeLoad,
        Cmd::UdsEngine, Cmd::GearTx, Cmd::UdsGear, Cmd::EngineTx
    };
    void resetScan(){
        authorized=false;
        view.scanning=false;
        view.clearResult=view.failure=Status::Waiting;
        view.reportId=view.scannedAt=0;
        scanCmd=Cmd::None;
        for(auto& list:view.faults) list={};
        for(auto& frame:view.snapshot) frame={};
    }
    void beginScan(Status cleared=Status::Waiting){
        resetScan();
        view.clearResult=cleared;
        view.scanning=true;
        step=0;
        scanCmd=sequence[step];
    }
    void finishScan(){
        authorized=false;
        view.scanning=false;
        scanCmd=Cmd::None;
        view.reportId=++reportSerial;
        view.scannedAt=millis();
        publish();
    }
    void interruptScan(Status reason){
        if(!view.scanning) return;
        view.failure=reason;
        finishScan();
    }
    void record(Cmd cmd, Result result) {
        if(moduleCmd(cmd) || diagnostic(cmd)){
            if(!view.scanning || scanCmd!=cmd) return;
            if(cmd==Cmd::CheckStopped){
                if(result.status!=Status::Ok || result.value!=0){
                    view.clearResult=result.status==Status::Ok?Status::Range:result.status;
                    finishScan();
                } else {
                    authorized=true;
                    scanCmd=target%2?Cmd::GearTx:Cmd::EngineTx;
                }
                return;
            }
            if(authorized){
                if(clearing(cmd)){
                    authorized=false;
                    view.clearResult=result.status;
                    scanCmd=Cmd::EngineTx;
                } else scanCmd=target==0?Cmd::ClearObd:target==1?Cmd::ClearObdGear:target==2?Cmd::ClearEngine:Cmd::ClearGear;
                return;
            }
            if(step==sizeof(sequence)/sizeof(*sequence)){
                beginScan(view.clearResult); // restored 7E0 after clear
                return;
            }
            if(broadcast(cmd) || moduleRead(cmd)){
                auto& list=view.faults[broadcast(cmd)?index(cmd)-index(Cmd::StoredDtc):cmd==Cmd::UdsEngine?3:4];
                list=result.status==Status::Ok?elm.codes:DtcList{};
                list.status=result.status;
                list.nrc=result.nrc;
            } else if(cmd>=Cmd::Mil && cmd<=Cmd::FreezeLoad){
                view.snapshot[index(cmd)-index(Cmd::Mil)]=result;
            }
            ++step;
            if(cmd==Cmd::FreezeCode && (result.status!=Status::Ok || !result.value)) step+=3;
            if(step==sizeof(sequence)/sizeof(*sequence)) finishScan();
            else scanCmd=sequence[step];
            publish();
            return;
        }
        const auto now = millis();
        bool changed=false;
        if(loggingOn && (direct(cmd) || (cmd>=Cmd::RegenRaw && cmd<=Cmd::RegenStats))){
            auto& prev=monitor.trials[slotOf(cmd)];
            changed=prev.cmd!=cmd || prev.result.status!=result.status || strcmp(prev.result.raw,result.raw);
        }
        monitor.accept(cmd, result, now);
        if (autoWanted && !monitor.checking() && monitor.obdReady(now))
            monitor.startStream(now);
        if(loggingOn && monitor.streaming && !local(cmd)){
            char decoded[64];
            outcome(decoded, sizeof decoded, Entry{cmd,result,now});
            CsvLine line{};
            line.changed=changed;
            int n=snprintf(line.text,sizeof line.text,"%lu;%lu;%s;%s;%s;%s;%s;TEST;%s;%lu;%d;%s\n",
                static_cast<unsigned long>(now),static_cast<unsigned long>(monitor.batchStart),
                fastBoot?"DPF":profileName(monitor.profile),command(cmd),result.raw,decoded,description(result.status),
                monitor.heat(now)==Heat::Hot?"TEMP_HIGH":
                    (monitor.validTrial(Cmd::Inlet,now)?"TEMP_LOW":"NA"),
                static_cast<unsigned long>(monitor.temp.active?now-monitor.temp.start:0),
                monitor.temp.peak,alertName(monitor.alert(now)));
            if (n<0 || size_t(n)>=sizeof line.text || xQueueSend(csv,&line,0)!=pdTRUE) ++lost;
        }
        if (monitor.elmReady && result.status == Status::Ok && !saved.same(selected)) {
            if (storage && prefs.putBytes("peer",&selected,sizeof selected)==sizeof selected)
                saved = selected;
            view.saved = saved.same(selected);
        }
        if (monitor.obdReady(now)) backoff = 1000;
    }
    void close() {
        interruptScan(Status::Link);
        if(!view.reportId) resetScan();
        receiving = 0;
        channel = nullptr;
        writer = nullptr;
        elm.reset();
        xQueueReset(packets);
        overrun = false;
        monitor.disconnect();
        if (isUp()) client->disconnect();
    }
    void retry(Link reason = Link::Retry) {
        close();
        view.link = reason;
        retryAt = millis() + backoff;
        if (backoff < 30000) backoff = backoff >= 16000 ? 30000 : 2*backoff;
        publish();
    }
    bool bind(const NimBLEUUID& service, const NimBLEUUID& rxId, const NimBLEUUID& txId) {
        auto* s = client->getService(service);
        if (!s) return false;
        auto* rx = s->getCharacteristic(rxId);
        auto* tx = s->getCharacteristic(txId);
        if (!rx || !tx || !(rx->canNotify() || rx->canIndicate()) ||
            !(tx->canWrite() || tx->canWriteNoResponse())) return false;
        if (!rx->getDescriptor(NimBLEUUID(uint16_t(0x2902)))) return false;
        if (!rx->subscribe(rx->canNotify(), notification, true)) return false;
        channel = rx;
        writer = tx;
        return true;
    }
    void connectPeer() {
        view.link = Link::Connecting;
        publish();
        if (!client || !client->connect(NimBLEAddress(std::string(selected.address),selected.type))) {
            retry();
            return;
        }
        view.fallback = !bind(NimBLEUUID(vgateService),NimBLEUUID(vgateChannel),NimBLEUUID(vgateChannel));
        if (view.fallback && !bind(NimBLEUUID(uint16_t(0xFFF0)), NimBLEUUID(uint16_t(0xFFF1)),
                                   NimBLEUUID(uint16_t(0xFFF2)))) {
            retry(Link::NoGatt);
            return;
        }
        // Do not show codes from a previous connection as live readings.
        resetScan();
        view.link = Link::Connected;
        publish();
    }
    void scan() {
        view.link = Link::Searching;
        view.count = 0;
        ++view.generation;
        publish();
        auto* scanner = NimBLEDevice::getScan();
        scanner->setActiveScan(true);
        scanner->setMaxResults(60);
        auto list = scanner->start(4, false);
        int remembered = -1;
        for (int i=0; i<list.getCount() && view.count<slots; ++i) {
            auto ad = list.getDevice(i);
            if (!ad.haveName()) continue;
            const auto name = ad.getName();
            const bool ios = !strcasecmp(name.c_str(),"IOS-Vlink");
            if (!ios && strcasecmp(name.c_str(),"Vgate iCar Pro") &&
                strcasecmp(name.c_str(),"iCar Pro")) continue;
            if (name.size() != strlen(name.c_str())) continue;
            auto address = ad.getAddress();
            auto& peer = peers[view.count];
            snprintf(peer.address,sizeof peer.address,"%s",address.toString().c_str());
            peer.type = address.getType();
            uint16_t tag = 1;
            for (auto c : peer.address) tag = uint16_t(tag*31u + c);
            view.choices[view.count] = {ios, ad.getRSSI(),tag};
            if (peer.same(saved)) remembered = int(view.count);
            ++view.count;
        }
        scanner->clearResults();
        if (uxQueueMessagesWaiting(actions)) return;
        if (automatic && !view.saved && view.count==1) remembered=0;
        if (remembered >= 0 && view.count == 1) {
            selected = peers[remembered];
            connectPeer();
        } else if (view.count) {
            view.link = Link::Choose;
            publish();
        } else retry();
    }
    void handle(Event e) {
        if(view.scanning) return;
        if (monitor.demo && e.action != Action::Live) return;
        switch (e.action) {
        case Action::Select:
            if (view.link == Link::Choose && e.generation == view.generation && e.selection < view.count) {
                selected = peers[e.selection];
                connectPeer();
            }
            break;
        case Action::Scan:
            close();
            autoWanted=automatic;
            monitor.changeProfile(automatic?Profile::Dpf:Profile::Basic);
            if (storage) prefs.remove("peer");
            saved = Peer{};
            view.saved = false;
            view.count = 0;
            retryAt = millis();
            view.link = Link::Searching;
            break;
        case Action::ProfileObd:
        case Action::ProfileDpf:
            autoWanted=automatic && e.action==Action::ProfileDpf;
            monitor.changeProfile(e.action == Action::ProfileDpf ? Profile::Dpf : Profile::Basic);
            retry();
            break;
        case Action::Verify: monitor.beginVerification(millis()); break;
        case Action::Stream:
            if (automatic && monitor.profile==Profile::Dpf) autoWanted=true;
            if (!elm.busy() || !probe(elm.current())) monitor.startStream(millis());
            break;
        case Action::Batch: monitor.beginVerification(millis(),true); break;
        case Action::Cancel: autoWanted=false; monitor.cancelVerification(); break;
        case Action::Resume:
            monitor.resume();
            retryAt = millis();
            if (view.link == Link::Paused) view.link = Link::Searching;
            break;
        case Action::Demo:
            close();
            // The UI enters DEMO only after the actual disconnect event.
            while (isUp()) vTaskDelay(pdMS_TO_TICKS(20));
            monitor.simulation(true);
            demoTime = millis();
            view.link = Link::Demo;
            break;
        case Action::ReadDtc:
            if(view.link==Link::Connected && monitor.elmReady && !monitor.paused) beginScan();
            break;
        case Action::ClearDtc:
            if(view.link==Link::Connected && monitor.obdReady(millis()) &&
               view.reportId==e.generation && clearable(view,e.selection)){
                target=e.selection;
                view.scanning=true;
                view.reportId=0;
                step=sizeof(sequence)/sizeof(*sequence);
                scanCmd=Cmd::CheckStopped;
            }
            break;
        case Action::Live:
            monitor.simulation(false);
            if (automatic) { monitor.changeProfile(Profile::Dpf); autoWanted=true; }
            view.link = Link::Searching;
            retryAt = millis();
            break;
        default: break;
        }
        publish();
    }
    void pump() {
        if (!isUp()) {
            interruptScan(Status::Link);
            if (elm.busy() && !moduleCmd(elm.current())) record(elm.current(), {Status::Link});
            retry();
            return;
        }
        if (elm.busy()) {
            Cmd cmd = elm.current();
            auto r = elm.tick(millis());
            Packet packet;
            if (overrun.exchange(false)) r = {Status::Overflow};
            while (r.status == Status::Waiting && xQueueReceive(packets,&packet,0) == pdTRUE) {
                if (packet.token == token) r = elm.feed(packet.data,packet.size,millis());
            }
            if (r.status == Status::Waiting) return;
            receiving = 0;
            // An unsupported service with a complete prompt must not abort the scan.
            if(diagnostic(cmd) && elm.receivedPrompt() && r.status!=Status::Pending){
                record(cmd,r);
                return;
            }
            // Never reuse a possibly desynchronised channel after a lost prompt.
            if (((local(cmd) || (moduleCmd(cmd) && !moduleRead(cmd))) && r.status != Status::Ok) || r.status == Status::Overflow ||
                r.status == Status::Timeout || r.status == Status::Format ||
                r.status == Status::Multiple || r.status == Status::Pending) {
                interruptScan(r.status);
                if(!moduleCmd(cmd) && !diagnostic(cmd)) record(cmd,r);
                retry();
                return;
            }
            record(cmd,r);
        }
        uint32_t now = millis();
        monitor.focus=focus.load();
        Cmd cmd = view.scanning ? scanCmd : monitor.next(now);
        if (!allowed(cmd,monitor.profile,monitor.checking(),view.scanning?monitor.elmReady:monitor.obdReady(now),view.scanning,authorized)) return;
        if (!writer || !elm.start(cmd,now)) return;
        char line[16];
        auto length = snprintf(line,sizeof line,"%s\r",command(cmd));
        xQueueReset(packets);
        if (!++token) ++token;
        receiving = token;
        if (!writer->writeValue(reinterpret_cast<const uint8_t*>(line),length,writer->canWrite())) {
            interruptScan(Status::Link);
            if(!moduleCmd(cmd)) record(cmd,{Status::Link});
            retry();
        }
    }
public:
    void run() {
        monitor.settings=bootSettings;
        monitor.fast=fastBoot;
        autoWanted=automatic;
        if (automatic) monitor.changeProfile(Profile::Dpf);
        storage = prefs.begin("dpf01",false);
        if (storage && prefs.getBytesLength("peer")==sizeof saved) {
            view.saved = prefs.getBytes("peer",&saved,sizeof saved)==sizeof saved;
        }
        NimBLEDevice::init("");
        client = NimBLEDevice::createClient();
        if (client) client->setConnectTimeout(5);
        while (true) {
            Event event;
            if (xQueueReceive(actions,&event,0)==pdTRUE) handle(event);
            uint32_t now = millis();
            monitor.checkSilence(now);
            if (monitor.demo) {
                if (now - demoTime >= 500) {
                    demoTime = now;
                    monitor.demoSample((now/12000)%2,now);
                }
            } else if (monitor.paused) {
                if (view.link != Link::Paused) { close(); view.link = Link::Paused; }
            } else if (view.link == Link::Connected) pump();
            else if (view.link != Link::Choose && int32_t(now - retryAt) >= 0 && !isUp()) scan();
            if (millis()-lastPublish >= 100) publish();
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
};
void worker(void*) {
    static Session session;
    session.run();
}
} // namespace
bool readCsv(CsvLine& line) { return csv && xQueueReceive(csv,&line,0)==pdTRUE; }
unsigned lostCsv() { return lost.load(); }
void setFocus(Focus f){focus=f;}
void startBle(bool automaticDpf, Settings settings,bool quick,bool logging) {
    loggingOn=logging;
    fastBoot=quick;
    if (settings.valid()) bootSettings=settings;
    automatic=automaticDpf;
    csv=logging ? xQueueCreate(32,sizeof(CsvLine)) : nullptr;
    actions = xQueueCreate(8,sizeof(Event));
    views = xQueueCreate(1,sizeof(View));
    packets = xQueueCreate(32,sizeof(Packet));
    if ((logging && !csv) || !actions || !views || !packets || xTaskCreate(worker,"dpf-ble",10240,nullptr,2,nullptr) != pdPASS)
        abort();
}
bool readView(View& view) { return xQueueReceive(views,&view,0) == pdTRUE; }
bool request(Event event) { return xQueueSend(actions,&event,0) == pdTRUE; }
} // namespace dpf
