#ifndef TSSI_H
#define TSSI_H

#include <stdbool.h>
#include <stdint.h>

enum {
    TSSI_BMS_FAULT = 1u << 0,
    TSSI_IMD_FAULT = 1u << 1,
    TSSI_FRAME_SIZE = 8,
    TSSI_HEARTBEAT_MS = 1000
};

typedef struct {
    uint16_t id;
    uint8_t data[TSSI_FRAME_SIZE];
} TssiFrame;

typedef struct {
    uint32_t last_heartbeat_ms;
    uint8_t faults;
    uint8_t next_counter;
} Tssi;

// Pass true for an asserted fault, after interpreting the electrical inputs.
void tssi_init(Tssi *tssi, uint32_t now_ms, bool bms_fault, bool imd_fault);
bool tssi_update_faults(Tssi *tssi, uint32_t observed_ms, bool bms_fault,
                        bool imd_fault, TssiFrame *frame);
bool tssi_heartbeat(Tssi *tssi, uint32_t now_ms, uint8_t errors, TssiFrame *frame);

#endif
