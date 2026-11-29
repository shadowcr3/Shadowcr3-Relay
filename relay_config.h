#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr uint8_t PIN_NRF_CE   = 4;
constexpr uint8_t PIN_NRF_CSN  = 5;
constexpr uint8_t PIN_SPI_SCK  = 18;
constexpr uint8_t PIN_SPI_MISO = 19;
constexpr uint8_t PIN_SPI_MOSI = 23;
constexpr uint8_t PIN_PTT      = 27;  
constexpr uint8_t PIN_VOL_UP   = 32;  
constexpr uint8_t PIN_VOL_DOWN = 33;
constexpr uint8_t PIN_LED      = 2;   
constexpr uint8_t PIN_MIC      = 34;  
constexpr uint8_t PIN_BATT     = 35;  
constexpr uint8_t PIN_SPK_DAC  = 25;  


constexpr uint32_t SAMPLE_RATE_HZ   = 8000;
constexpr uint32_t SAMPLE_PERIOD_US = 1000000UL / SAMPLE_RATE_HZ;  
constexpr int      MIC_GAIN_X8      = 8;    
constexpr float    HPF_CUTOFF_HZ    = 200;  
constexpr uint8_t  DEFAULT_VOLUME   = 6;   
constexpr uint8_t  MAX_VOLUME       = 8;

#define RELAY_ENABLE_BATTERY_MONITOR 0
constexpr uint32_t BATT_DIVIDER_RATIO_X100 = 200;  
constexpr uint32_t BATT_LOW_MV      = 3400;
constexpr uint32_t BATT_CRITICAL_MV = 3200;
constexpr uint32_t BATT_HYST_MV     = 100;

constexpr uint8_t RF_CHANNEL = 80;
constexpr uint16_t RF_DATA_RATE_KBPS = 1000;
constexpr uint8_t RF_PA_LEVEL = 1;

constexpr uint8_t FRAME_SAMPLES     = 20;
constexpr uint8_t FRAME_DATA_BYTES  = FRAME_SAMPLES / 2;
constexpr uint8_t ADPCM_STATE_BYTES = 3;
constexpr uint8_t PLAIN_BYTES       = ADPCM_STATE_BYTES + 2 * FRAME_DATA_BYTES;  

constexpr uint8_t  PACKET_SIZE      = 32;  
constexpr uint8_t  SEC_HEADER_BYTES = 5;
constexpr uint8_t  TAG_BYTES        = 4;
constexpr uint8_t  KEY_BYTES        = 16;  
constexpr uint32_t COUNTER_MAX      = 0xFFFFFF;  
constexpr uint16_t EPOCH_MAX        = 0xFFFE;   
constexpr uint32_t AUTH_ALERT_THRESHOLD = 50;
static_assert(SEC_HEADER_BYTES + PLAIN_BYTES + TAG_BYTES == PACKET_SIZE, "packet must fill 32 bytes");
constexpr size_t   RING_SIZE           = 1024;                  
constexpr size_t   PREBUFFER_SAMPLES   = 10 * FRAME_SAMPLES;    
constexpr size_t   HIGH_WATER_SAMPLES  = 24 * FRAME_SAMPLES;    
constexpr uint8_t  MAX_CONCEAL_FRAMES  = 8;                     
constexpr uint32_t BURST_GAP_MS        = 60;                    
constexpr uint32_t FLUSH_TICKS         = 800;                   