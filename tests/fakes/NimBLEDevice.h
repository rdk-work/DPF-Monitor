// Simulate BLE scanning and GATT traffic.
#pragma once
inline bool stoppedMotor=false;
#include "Arduino.h"
struct NimBLEUUID {
    int code;
    NimBLEUUID(uint16_t n):code(n){}
    NimBLEUUID(const char* s):code(!strcmp(s,"e7810a71-73ae-499d-8c15-faa9aef0c3f2")?1:
        !strcmp(s,"bef8d6c9-9c21-4c9e-b632-bd58c1009f9f")?2:-1){}
};
struct NimBLEAddress {
    std::string value;
    uint8_t type;
    NimBLEAddress(std::string v,uint8_t t):value(v),type(t){}
    std::string toString() { return value; }
    uint8_t getType() { return type; }
};
struct Ad {
    const char* name;
    const char* addr;
    bool haveName() { return true; }
    std::string getName() { return name; }
    NimBLEAddress getAddress() { return {addr,1}; }
    int getRSSI() { return -57; }
};
inline std::vector<Ad> ads;
struct Scanner {
    void setActiveScan(bool) {}
    void setMaxResults(int) {}
    Scanner start(int,bool) { return {}; }
    int getCount() { return int(ads.size()); }
    Ad getDevice(int i) { return ads.at(i); }
    void clearResults() {}
};
inline std::vector<std::string> writes;
inline bool noEcu=false;
struct NimBLERemoteCharacteristic {
    using Handler=void(*)(NimBLERemoteCharacteristic*,uint8_t*,size_t,bool);
    bool listen,write;
    Handler handler=nullptr;
    bool canNotify() { return listen; }
    bool canIndicate() { return false; }
    bool canWrite() { return write; }
    bool canWriteNoResponse() { return false; }
    bool getDescriptor(NimBLEUUID u) { return u.code==0x2902; }
    bool subscribe(bool notify,Handler cb,bool ack) { handler=cb; return listen && notify && ack; }
    bool writeValue(const uint8_t*,size_t,bool);
};
inline bool hotTest=false;
inline NimBLERemoteCharacteristic vgate{true,false},rx{true,false},tx{false,false};
inline bool rejectFlow=false, dropOnce=false;
inline bool NimBLERemoteCharacteristic::writeValue(const uint8_t* p,size_t n,bool ack) {
    if (!ack || !write || !n || p[n-1]!='\r') abort();
    std::string cmd(reinterpret_cast<const char*>(p),n-1);
    writes.push_back(cmd);
    auto* source=this==&tx?&rx:&vgate;
    if (!source->handler) abort();
    std::string reply=cmd.substr(0,2)=="AT"?"OK":noEcu?"NO DATA":
        cmd=="0101"?"7E8 06 41 01 83 00 00 00":
        cmd=="020200"?"7E8 05 42 02 00 20 02":
        cmd=="0A"?"7E8 02 4A 00":
        cmd=="14FFFFFF"?"7E8 01 54":
        cmd=="04"?"7E8 01 44":
        cmd=="19020D"?(writes.at(writes.size()-2)=="ATSH7E1"?"NO DATA":"7E8 07 59 02 FF 91 23 12 09"):
        cmd=="03"?"7E8 10 08 43 03 20 02 24 53\r7E8 21 04 01":
        cmd=="07"?"7E8 02 47 00":
        cmd=="010C"?"7E8 04 41 0C 0F A0":cmd=="0105"?"7E8 03 41 05 5A":
        hotTest && cmd=="2211B2"?"7E8 05 62 11 B2 1C 40":
        cmd=="0180"?"7E8 06 41 80 00 20 00 00":
        cmd=="018B"?"7E8 10 09 41 8B 03 03 00 00\r7E8 21 00 00 00":
        cmd=="229D63"?"7E8 10 0A 62 9D 63 03 01 44\r7E8 21 00 01 00 20 55 55 55":
        cmd=="22114F"?"7E8 05 62 11 4F 00 64":"7E8 03 7F 22 31";
    if(cmd=="19020D" && dropOnce){ dropOnce=false;return true; }
    if(cmd=="ATSH7DF" && rejectFlow) reply="?";
    if(cmd=="010C" && stoppedMotor) reply="7E8 04 41 0C 00 00";
    reply=cmd+"\r"+reply+"\r>";
    auto* bytes=reinterpret_cast<uint8_t*>(reply.data());
    source->handler(source,bytes,4,true);
    source->handler(source,bytes+4,reply.size()-4,true);
    return true;
}
struct Service {
    bool primary;
    NimBLERemoteCharacteristic* getCharacteristic(NimBLEUUID u) {
        if (primary) return u.code==2?&vgate:nullptr;
        return u.code==0xfff1?&rx:u.code==0xfff2?&tx:nullptr;
    }
};
struct NimBLEClient {
    bool online=false;
    Service a{true},b{false};
    std::string selected;
    void setConnectTimeout(int){}
    bool connect(NimBLEAddress addr) { selected=addr.value; online=addr.type==1; return online; }
    bool isConnected() {return online;}
    void disconnect(){online=false;}
    Service* getService(NimBLEUUID u) { return u.code==1?&a:u.code==0xfff0?&b:nullptr; }
};
inline NimBLEClient clientStub;
inline Scanner scannerStub;
struct NimBLEDevice {
    static void init(const char*) {}
    static Scanner* getScan() { return &scannerStub; }
    static NimBLEClient* createClient() { return &clientStub; }
};
