// Obsługa dźwiękowych powiadomień monitora.
#pragma once
#include "core/monitor.h"
#include <driver/i2s.h>
#include <Wire.h>
namespace sound {
constexpr auto port=I2S_NUM_1;
static QueueHandle_t queue=nullptr;
static void play(void*) {
    // 16 kHz, stereo. Each 20 ms buffer has 20 complete periods.
    constexpr int16_t wave[]={0,2300,4200,5500,6000,5500,4200,2300,0,-2300,-4200,-5500,-6000,-5500,-4200,-2300};
    int16_t samples[640];
    uint8_t count;
    for (;;) {
        if (xQueueReceive(queue,&count,portMAX_DELAY)!=pdTRUE) continue;
        for (int block=0;block<20;++block) {
            bool on=count==1 ? block<18 : block<6 || (block>=11 && block<17);
            for (int j=0;j<640;++j) samples[j]=on?wave[(j/2)%16]:0;
            size_t sent=0;
            if (i2s_write(port,samples,sizeof samples,&sent,pdMS_TO_TICKS(100))!=ESP_OK) break;
        }
    }
}
static void init() {
    i2s_config_t cfg{};
    cfg.mode=i2s_mode_t(I2S_MODE_MASTER|I2S_MODE_TX);
    cfg.sample_rate=16000;
    cfg.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format=I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count=4;
    cfg.dma_buf_len=160;
    cfg.tx_desc_auto_clear=true;
    i2s_pin_config_t pin{};
    pin.mck_io_num=-1; pin.bck_io_num=41; pin.ws_io_num=43;
    pin.data_out_num=42; pin.data_in_num=-1;
    if (i2s_driver_install(port,&cfg,0,nullptr)!=ESP_OK) return;
    if (i2s_set_pin(port,&pin)!=ESP_OK) { i2s_driver_uninstall(port); return; }
    i2s_zero_dma_buffer(port);
    // Cardputer ADV ES8311 DAC, clock from BCLK (M5Unified.inl, Cardputer ADV).
    constexpr uint8_t dac[][2]={{0,128},{1,181},{2,24},{13,1},{18,0},{19,16},{50,178},{55,8}};
    for (auto& pair:dac) {
        Wire.beginTransmission(0x18);
        Wire.write(pair[0]); Wire.write(pair[1]);
        if (Wire.endTransmission()!=0) { i2s_driver_uninstall(port); return; }
    }
    queue=xQueueCreate(2,sizeof(uint8_t));
    if (queue && xTaskCreate(play,"alerts",4096,nullptr,1,nullptr)!=pdPASS) {
        vQueueDelete(queue); queue=nullptr;
    }
}
static void update(dpf::Alert a) {
    static auto previous=dpf::Alert::Missing;
    uint8_t n=dpf::beeps(previous,a);
    previous=a;
    if (queue && n) xQueueSend(queue,&n,0);
}
}
