// Track screen state and key presses.
#pragma once
#include "core/session.h"
#include "core/history.h"

namespace adv {
constexpr int width = 240, height = 135;
// TCA8418: keydown flag in bit 7. Physical keyboard is folded into 7 x 8.
constexpr uint8_t position(int row, int column) {
    return 1 + (column/2)*10 + (column%2)*4 + row;
}
constexpr char key(uint8_t raw) {
    if (!(raw & 0x80)) return 0;
    switch (raw & 0x7f) {
        case position(0,0):
        case position(0,13): return '\b';
        case position(2,13): return '\r';
        case position(3,13): return ' ';
        case position(2,11): return ';';
        case position(3,11): return '.';
        case position(3,10): return ',';
        case position(3,12): return '/';
        case position(2,5): return 'f';
        case position(2,7): return 'h';
        case position(2,9): return 'k';
        case position(3,9): return 'm';
        case position(3,6): return 'v';
        case position(1,9): return 'o';
        case position(2,6): return 'g';
        case position(2,2): return 'a';
        case position(1,3): return 'e';
        case position(1,2): return 'w';
        case position(2,3): return 's';
        case position(2,4): return 'd';
        case position(2,10): return 'l';
        case position(1,4): return 'r';
        case position(1,5): return 't';
        case position(1,8): return 'i';
        case position(1,10): return 'p';
        case position(3,8): return 'n';
        default: return 0;
    }
}
enum class Page { Main, Details, Menu, Info, Adapters, Profile, Trials, Log, Auto, Injectors, Signals, RegenTest, Direct, Forget, Motor, History, Stats, Plot, Wifi, Confirm };
struct Screen {
    const char* sd="SD —";
    Page page = Page::Main;
    dpf::History history;
    bool wasRed=false;
    const char* apName="";
    const char* password="";
    const char* status="";
    const char* digest="";
    unsigned row = 0, rawPage = 0;
    uint32_t selectionGeneration = 0;
    void open(Page p) { page=p; row=rawPage=0; }
    dpf::Event press(char k,const dpf::View& v,uint32_t now);
    void draw(uint16_t* pixels,const dpf::View& v,uint32_t now);
};
} // namespace adv
