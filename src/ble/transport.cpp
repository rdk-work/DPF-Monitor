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
    if (length <= sizeof p.data) {
        p.token = tag;
        p.size = length;
        memcpy(p.data, bytes, length);
        if (xQueueSend(packets, &p, 0) == pdTRUE) return;
    }
    overrun = true;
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
bool fastBoot=false;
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
    void record(Cmd cmd, Result result) {
        const auto now = millis();
        bool changed=false;
        if(direct(cmd) || (cmd>=Cmd::RegenRaw && cmd<=Cmd::RegenStats)){
            auto& prev=monitor.trials[slotOf(cmd)];
            changed=prev.cmd!=cmd || prev.result.status!=result.status || strcmp(prev.result.raw,result.raw);
        }
        monitor.accept(cmd, result, now);
        char decoded[64];
        outcome(decoded, sizeof decoded, Entry{cmd,result,now});
        const char* mode = !uds(cmd) ? "OBD/ELM" : (approved(cmd) ? "LIVE" : "PROBA");
        Serial.printf("%lu;%s;%s;%s;%s;%s;%s\n", static_cast<unsigned long>(now),
            profileName(monitor.profile),command(cmd),result.raw,decoded,description(result.status),mode);
        if (autoWanted && !monitor.checking() && monitor.obdReady(now))
            monitor.startStream(now);
        if (monitor.streaming && !local(cmd)) {
            CsvLine line{};
            line.changed=changed;
            int n=snprintf(line.text,sizeof line.text,"%lu;%lu;CFFB;%s;%s;%s;%s;TEST;%s;%lu;%d;%s\n",
                static_cast<unsigned long>(now),static_cast<unsigned long>(monitor.batchStart),
                command(cmd),result.raw,decoded,description(result.status),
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
            monitor.changeProfile(automatic?Profile::Cffb:Profile::Basic);
            if (storage) prefs.remove("peer");
            saved = Peer{};
            view.saved = false;
            view.count = 0;
            retryAt = millis();
            view.link = Link::Searching;
            break;
        case Action::ProfileObd:
        case Action::ProfileCffb:
            autoWanted=automatic && e.action==Action::ProfileCffb;
            monitor.changeProfile(e.action == Action::ProfileCffb ? Profile::Cffb : Profile::Basic);
            retry();
            break;
        case Action::Verify: monitor.beginVerification(millis()); break;
        case Action::Stream:
            if (automatic && monitor.profile==Profile::Cffb) autoWanted=true;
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
        case Action::Live:
            monitor.simulation(false);
            if (automatic) { monitor.changeProfile(Profile::Cffb); autoWanted=true; }
            view.link = Link::Searching;
            retryAt = millis();
            break;
        default: break;
        }
        publish();
    }
    void pump() {
        if (!isUp()) {
            if (elm.busy()) record(elm.current(), {Status::Link});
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
            record(cmd,r);
            // Never reuse a possibly desynchronised channel after a lost prompt.
            if ((local(cmd) && r.status != Status::Ok) || r.status == Status::Overflow ||
                r.status == Status::Timeout || r.status == Status::Format ||
                r.status == Status::Multiple || r.status == Status::Pending) {
                retry();
                return;
            }
        }
        uint32_t now = millis();
        monitor.focus=focus.load();
        Cmd cmd = monitor.next(now);
        if (!allowed(cmd,monitor.profile,monitor.checking(),monitor.obdReady(now))) return;
        if (!writer || !elm.start(cmd,now)) return;
        char line[16];
        auto length = snprintf(line,sizeof line,"%s\r",command(cmd));
        xQueueReset(packets);
        if (!++token) ++token;
        receiving = token;
        if (!writer->writeValue(reinterpret_cast<const uint8_t*>(line),length,writer->canWrite())) {
            record(cmd,{Status::Link});
            retry();
        }
    }
public:
    void run() {
        monitor.settings=bootSettings;
        monitor.fast=fastBoot;
        autoWanted=automatic;
        if (automatic) monitor.changeProfile(Profile::Cffb);
        storage = prefs.begin("dpf01",false);
        if (storage && prefs.getBytesLength("peer")==sizeof saved) {
            view.saved = prefs.getBytes("peer",&saved,sizeof saved)==sizeof saved;
        }
        NimBLEDevice::init("");
        client = NimBLEDevice::createClient();
        if (client) client->setConnectTimeout(5);
        Serial.println("ms;profil;zapytanie;odpowiedz;dekodowanie;status;tryb");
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
bool readCsv(CsvLine& line) { return xQueueReceive(csv,&line,0)==pdTRUE; }
unsigned lostCsv() { return lost.load(); }
void setFocus(Focus f){focus=f;}
void startBle(bool automaticCffb, Settings settings,bool quick) {
    fastBoot=quick;
    if (settings.valid()) bootSettings=settings;
    automatic=automaticCffb;
    csv=xQueueCreate(32,sizeof(CsvLine));
    actions = xQueueCreate(8,sizeof(Event));
    views = xQueueCreate(1,sizeof(View));
    packets = xQueueCreate(16,sizeof(Packet));
    if (!csv || !actions || !views || !packets || xTaskCreate(worker,"dpf-ble",10240,nullptr,2,nullptr) != pdPASS)
        abort();
}
bool readView(View& view) { return xQueueReceive(views,&view,0) == pdTRUE; }
bool request(Event event) { return xQueueSend(actions,&event,0) == pdTRUE; }
} // namespace dpf
