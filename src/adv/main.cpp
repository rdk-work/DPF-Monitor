#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <Preferences.h>
#include "sound.h"
#include "ble/transport.h"
#include "ui.h"
#include "portal.h"
// One-shot mode request must survive software restart without startup initialization.
RTC_NOINIT_ATTR volatile uint32_t wifiBoot;

namespace {
constexpr int cs=37, resetPin=33, dc=34, bl=38, sck=36, mosi=35;
constexpr int sda=8, scl=9, irq=11;
constexpr uint8_t tca=0x34;
SPIClass lcd(HSPI);
SPISettings bus(40000000,MSBFIRST,SPI_MODE0);
alignas(4) uint16_t frame[adv::width*adv::height];
adv::Screen screen;
Preferences memory;
dpf::Settings options;
bool wifiOnly=false, memoryOK=false;
void saveJournal() {
    auto& j=screen.history.book;
    if (!memoryOK || memory.putBytes("journal",&j,sizeof j)!=sizeof j)
        Serial.println("Blad zapisu historii");
}
dpf::View view;
bool keysReady=false, redraw=true;
uint32_t rendered=0, lastProbe=0, lastPoll=0;

// ADV uses FSPI for the card, independent of the display on HSPI.
// Only the foreground task touches FAT. A slow card cannot stall the BLE worker.
void serviceCsv() {
    static bool tried=false, ready=false, gap=false;
    static uint32_t attempt=0;
    static char path[32];
    dpf::CsvLine line;
    if (!dpf::readCsv(line)) return;
    if (!ready) {
        if (tried && millis()-attempt<15000) return;
        attempt=millis();
        if (!tried) SPI.begin(40,39,14,12);
        else SD.end();
        tried=true;
        if (SD.begin(12,SPI,10000000,"/sd",5,false)) {
            snprintf(path,sizeof path,"/DPF_%08lX.csv",static_cast<unsigned long>(esp_random()));
            if (!SD.exists(path)) {
                auto file=SD.open(path,FILE_APPEND);
                const char hdr[]="ms;start_ms;profil;zapytanie;raw;wynik;status;tryb;alarm_temp;czas_ms;max_dC;alarm_dpf\n";
                ready=file && file.print(hdr)==sizeof(hdr)-1;
                file.close();
                if (ready) Serial.println(path);
            }
        }
        screen.sd=ready?"SD OK":"Brak SD";
    }
    if (!ready) { gap=true; return; }
    auto file=SD.open(path,FILE_APPEND);
    if (!file || file.print(line.text)!=strlen(line.text)) {
        gap=true;
        ready=false;
        screen.sd="Błąd SD";
    }
    file.close();
    if (ready && (gap || dpf::lostCsv())) screen.sd="Luki SD";
}
void command(uint8_t op) {
    digitalWrite(dc,LOW);
    lcd.write(op);
    digitalWrite(dc,HIGH);
}
void displayInit() {
    pinMode(bl,OUTPUT);
    digitalWrite(bl,LOW);
    pinMode(cs,OUTPUT);
    digitalWrite(cs,HIGH);
    pinMode(dc,OUTPUT);
    pinMode(resetPin,OUTPUT);
    lcd.begin(sck,-1,mosi,cs);
    digitalWrite(resetPin,LOW);
    delay(20);
    digitalWrite(resetPin,HIGH);
    delay(120);
    lcd.beginTransaction(bus);
    digitalWrite(cs,LOW);
    command(0x11); // Sleep out
    delay(130);
    command(0x3a); lcd.write(0x55); // RGB565
    command(0x36); lcd.write(0x64); // MV, MX, MH, keyboard below LCD
    command(0x21); // IPS
    command(0x13);
    command(0x29);
    digitalWrite(cs,HIGH);
    lcd.endTransaction();
}
void show() {
    lcd.beginTransaction(bus);
    digitalWrite(cs,LOW);
    // ST7789V2 landscape: viewport (40,53) inside 320 x 240 GRAM.
    command(0x2a); lcd.write32((40u<<16) | (40+adv::width-1));
    command(0x2b); lcd.write32((53u<<16) | (53+adv::height-1));
    command(0x2c);
    lcd.writePixels(frame,sizeof frame);
    digitalWrite(cs,HIGH);
    lcd.endTransaction();
    ledcWrite(0,options.brightness*255/100);
}
bool writeReg(uint8_t reg,uint8_t value) {
    Wire.beginTransmission(tca);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission()==0;
}
int readReg(uint8_t reg) {
    Wire.beginTransmission(tca);
    Wire.write(reg);
    if (Wire.endTransmission(false)!=0 || Wire.requestFrom(tca,uint8_t(1))!=1) return -1;
    return Wire.read();
}
bool keyboardInit() {
    lastProbe=millis();
    if (!writeReg(0x1d,0x7f) || !writeReg(0x1e,0xff) || !writeReg(0x1f,0)) return false;
    for (int i=0;i<10;++i) {
        const int raw=readReg(0x04);
        if (raw<0) return false;
        if (!raw) break;
    }
    return writeReg(0x02,0x0f) && writeReg(0x01,0x01);
}
bool keyboardPoll(uint32_t now) {
    if (digitalRead(irq)==HIGH && now-lastPoll<50) return true;
    lastPoll=now;
    int count=readReg(0x03);
    if (count<0) return false;
    count &= 15;
    for (int i=0;i<count && i<10;++i) {
        const int raw=readReg(0x04);
        if (raw<0) return false;
        const char k=adv::key(raw);
        if (!k) continue;
        if (wifiOnly) { panel::key(k); continue; }
        if (k=='f' && screen.page==adv::Page::Confirm) {
            if (screen.history.book.recover()) saveJournal();
            for (int i=0;i<32;++i) serviceCsv();
            wifiBoot=0x44f00a;
            ESP.restart();
            return true;
        }
        auto event=screen.press(k,view,now);
        if (event.action!=dpf::Action::None && !dpf::request(event))
            Serial.println("Kolejka BLE zajęta");
        redraw=true;
    }
    if (!count && digitalRead(irq)==HIGH) return true;
    return writeReg(0x02,0x0f);
}
} // namespace

void setup() {
    Serial.begin(115200);
    wifiOnly=wifiBoot==0x44f00a && esp_reset_reason()==ESP_RST_SW;
    wifiBoot=0;
    memoryOK=memory.begin("adv10",false);
    auto& book=screen.history.book;
    if (memoryOK) {
        if (memory.getBytesLength("limits")==sizeof options)
            memory.getBytes("limits",&options,sizeof options);
        if (!options.valid()) options={};
        if (memory.getBytesLength("journal")==sizeof book)
            memory.getBytes("journal",&book,sizeof book);
        if (!book.valid()) book={};
        if (book.recover()) saveJournal();
    }
    displayInit();
    ledcSetup(0,12000,8);
    ledcAttachPin(bl,0);
    Serial.println(panel::marker);
    pinMode(irq,INPUT_PULLUP);
    Wire.begin(sda,scl,400000);
    Wire.setTimeOut(12);
    keysReady=keyboardInit();
    if (wifiOnly) {
        panel::begin(screen,options,memory);
        return;
    }
    if (options.audio) sound::init();
    Serial.printf("DPF Cardputer ADV / TCA8418 %s\n",keysReady?"OK":"?");
    screen.open(adv::Page::Auto);
    screen.draw(frame,view,millis());
    show();
    dpf::startBle(true,options);
}
void loop() {
    if (wifiOnly) panel::loop();
    else {
        dpf::readView(view);
        serviceCsv();
    }
    const auto now=millis();
    if (!wifiOnly && screen.history.update(view.monitor,now)) saveJournal();
    if (!wifiOnly && options.audio) sound::update(view.monitor.alert(now));
    if (keysReady) keysReady=keyboardPoll(now);
    else if (now-lastProbe>=2000) keysReady=keyboardInit();
    if (redraw || now-rendered>=250) {
        screen.draw(frame,view,now);
        if (!keysReady) {
            for (int i=0;i<adv::width*3;++i) frame[i]=0xf800;
        }
        show();
        rendered=now;
        redraw=false;
    }
    delay(8);
}
