// Initialize the display and read touch events.
#include "board.h"
#include <Arduino.h>
#include <initializer_list>
#include <SPI.h>
#include <Wire.h>

namespace board {
namespace {
SPISettings settings(20000000,MSBFIRST,SPI_MODE0);
// Before enabling FSPI, use slow explicit clock edges to isolate controller setup.
void sendByte(uint8_t v){
    for(int bit=7;bit>=0;--bit){
        digitalWrite(mosi,(v>>bit)&1);
        digitalWrite(sclk,HIGH);
        digitalWrite(sclk,LOW);
    }
}
void reg(uint8_t id,std::initializer_list<uint8_t> data={}) {
    digitalWrite(cs,LOW);
    digitalWrite(dc,LOW);
    sendByte(id);
    digitalWrite(dc,HIGH);
    for(auto byte:data) sendByte(byte);
    digitalWrite(cs,HIGH);
}
void initPanel(){
    // ST7789 240x320. Register values from Arduino_GFX ST7789 type 1.
    reg(0x01);delay(150);
    reg(0x11);delay(150);
    reg(0x3a,{0x55});reg(0x36,{madctl});
    reg(0xb0,{0x00,0xf0});reg(0xb2,{12,12,0,0x33,0x33});
    reg(0xb7,{0x35});reg(0xbb,{0x19});reg(0xc0,{0x2c});
    reg(0xc2,{1});reg(0xc3,{0x12});reg(0xc4,{0x20});reg(0xc6,{15});
    reg(0xd0,{0xa4,0xa1});
    reg(0xe0,{0xf0,9,19,18,18,43,60,68,75,27,24,23,29,33});
    reg(0xe1,{0xf0,9,19,12,13,39,59,68,77,11,23,23,29,33});
    reg(0x13);delay(10);reg(0x29);delay(30);reg(0x21);
}
void op(uint8_t cmd) {
    digitalWrite(dc,LOW);
    SPI.write(cmd);
    digitalWrite(dc,HIGH);
}
bool registers(uint8_t reg,uint8_t* out,uint8_t count) {
    Wire.beginTransmission(cst);
    Wire.write(reg);
    if (Wire.endTransmission(true)!=0) return false;
    if (Wire.requestFrom(cst,count)!=count) return false;
    for (unsigned i=0;i<count;++i) out[i]=Wire.read();
    return true;
}
}
void begin() {
    pinMode(sdCs,OUTPUT);
    digitalWrite(sdCs,HIGH); // The TF slot shares SPI with the LCD.
    pinMode(cs,OUTPUT);
    digitalWrite(cs,HIGH);
    pinMode(dc,OUTPUT);
    pinMode(backlight,OUTPUT);
    digitalWrite(backlight,LOW);
    pinMode(sclk,OUTPUT);pinMode(mosi,OUTPUT);
    digitalWrite(sclk,LOW);
    delay(150);
    initPanel();
    SPI.begin(sclk,miso,mosi,-1);
}
void beginTouch() {
    Wire.begin(sda,scl,400000);
    Wire.setTimeOut(10);
    uint8_t id=0;
    bool ok=registers(0xA7,&id,1);
    Serial.printf("LCD 240x320, CST816D=%s ID=%02X, flash=%u, PSRAM=%u\n",
                  ok?"ACK":"?",id,ESP.getFlashChipSize(),ESP.getPsramSize());
}
bool touch(Point& pt) {
    uint8_t d[5];
    if (!registers(0x02,d,5) || (d[0]&15)!=1 || (d[1]>>6)==1) return false;
    int x=((d[1]&15)<<8)|d[2], y=((d[3]&15)<<8)|d[4];
    if (x>=width || y>=height) return false;
    pt={x,y};
    return true;
}
void flush(uint16_t* pixels,int y,int rows) {
    SPI.beginTransaction(settings);
    digitalWrite(cs,LOW);
    op(0x2A); SPI.write(0); SPI.write(0); SPI.write(0); SPI.write(239);
    op(0x2B); SPI.write(y>>8); SPI.write(y&255); SPI.write((y+rows-1)>>8); SPI.write((y+rows-1)&255);
    op(0x2C);
    SPI.writePixels(pixels,width*rows*sizeof(uint16_t));
    digitalWrite(cs,HIGH);
    SPI.endTransaction();
}
void brightness(unsigned percent) {
    digitalWrite(backlight,HIGH);
    if(percent==85 || percent>=100 || !ledcSetup(0,5000,8)) return;
    ledcAttachPin(backlight,0);
    ledcWrite(0,percent*255/100);
}
} // namespace board
