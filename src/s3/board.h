// Wyprowadzenia płytki i interfejs sprzętowy.
#pragma once
#include <stdint.h>

namespace board {
// Waveshare ESP32-S3-Touch-LCD-2 (29667), both PCB revisions.
constexpr int sclk=39, mosi=38, miso=40, dc=42, cs=45, backlight=1, sdCs=41;
constexpr int sda=48, scl=47;
constexpr uint8_t cst=0x15;
constexpr uint8_t madctl=0;
constexpr int width=240,height=320;
struct Point { int x,y; };
void brightness(unsigned percent);
void begin();
bool touch(Point& pt);
void flush(uint16_t* pixels,int y=0,int rows=height);
void beginTouch();
} // namespace board
