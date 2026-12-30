// Symulacja czasu i kolejek w testach na komputerze.
#pragma once
// Only visible in the host transport test. One deterministic worker, no threads.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <deque>
#include <vector>
#include <cstdarg>

struct Queue {
    unsigned capacity, size;
    std::deque<std::vector<uint8_t>> data;
};
using QueueHandle_t=Queue*;
inline QueueHandle_t xQueueCreate(unsigned cap,unsigned size) { return new Queue{cap,size,{}}; }
inline bool xQueueSend(Queue* q,const void* p,int) {
    if (q->data.size()==q->capacity) return false;
    auto b=static_cast<const uint8_t*>(p);
    q->data.emplace_back(b,b+q->size);
    return true;
}
inline bool xQueueReceive(Queue* q,void* p,int) {
    if (q->data.empty()) return false;
    memcpy(p,q->data.front().data(),q->size);
    q->data.pop_front();
    return true;
}
inline void xQueueReset(Queue* q) { q->data.clear(); }
inline void xQueueOverwrite(Queue* q,const void* p) { xQueueReset(q); xQueueSend(q,p,0); }
inline unsigned uxQueueMessagesWaiting(Queue* q) { return q->data.size(); }
constexpr bool pdPASS=true,pdTRUE=true;
inline uint32_t clockMs=0;
inline uint32_t millis() { return clockMs; }
inline uint32_t pdMS_TO_TICKS(uint32_t n) { return n; }
inline void (*task)(void*)=nullptr;
inline bool xTaskCreate(void (*f)(void*),const char*,int,void*,int,void*) { task=f; return true; }
void vTaskDelay(uint32_t);
struct Log {
    std::string text;
    void println(const char* s) { text+=s; }
    void printf(const char* fmt,...) {
        char buf[256];
        va_list args;
        va_start(args,fmt);
        vsnprintf(buf,sizeof buf,fmt,args);
        va_end(args);
        text+=buf;
    }
};
inline Log Serial;
