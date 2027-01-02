// Track screen state and navigation.
#pragma once
#include "core/session.h"
#include "core/history.h"
#include "board.h"
namespace ui {
enum class Page { Boot, Main, Menu, Details, Engine, Inject, History, Raw, Adapters, Log, WifiAsk, Wifi, Settings, Faults, DemoAsk };
struct Screen {
    Page page=Page::Boot;
    dpf::History history;
    uint32_t boot=0, seen=0, rows=0, lastWrite=0;
    bool pressed=false, wifiRequest=false, alertBg=true, english=false;
    board::Point start{}, last{};
    unsigned index=0, faultTab=5;
    uint32_t archived=0, confirmation=0;
    unsigned target=0;
    const char* report="";
    int detail=-1;
    char path[32]{};
    const char *sd="SD ...", *apName="", *password="", *digest="", *status="";
    void open(Page p) { page=p; confirmation=0; index=0; faultTab=5; detail=-1; }
    dpf::Event input(const dpf::View& v,bool down,board::Point point,uint32_t now);
    void draw(uint16_t* pixels,const dpf::View& v,uint32_t now,int top=0,int bottom=320);
};
}
