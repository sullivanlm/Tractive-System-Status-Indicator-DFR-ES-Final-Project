#include "tssi.h"

enum {
    // Proposed IDs for the bench demo. Confirm allocation before bus use.
    FAULT_EVENT_ID = 0x500,
    HEARTBEAT_ID = 0x501,
    LAST_HEARTBEAT_COUNTER = 8
};

static uint8_t fault_bits(bool bms_fault, bool imd_fault)
{
    uint8_t bits = 0;
    if (bms_fault) {
        bits |= TSSI_BMS_FAULT;
    }
    if (imd_fault) {
        bits |= TSSI_IMD_FAULT;
    }
    return bits;
}

static TssiFrame make_frame(uint16_t id, uint8_t faults, uint8_t detail,
                            uint8_t counter, uint32_t time_ms)
{
    return (TssiFrame){
        .id = id,
        .data = {faults, detail, counter, 0,
                 (uint8_t)time_ms, (uint8_t)(time_ms >> 8),
                 (uint8_t)(time_ms >> 16), (uint8_t)(time_ms >> 24)}
    };
}

void tssi_init(Tssi *tssi, uint32_t now_ms, bool bms_fault, bool imd_fault)
{
    *tssi = (Tssi){.last_heartbeat_ms = now_ms,
                   .faults = fault_bits(bms_fault, imd_fault)};
}

bool tssi_update_faults(Tssi *tssi, uint32_t observed_ms, bool bms_fault,
                        bool imd_fault, TssiFrame *frame)
{
    uint8_t faults = fault_bits(bms_fault, imd_fault);
    uint8_t changed = (uint8_t)(tssi->faults ^ faults);
    if (changed == 0) {
        return false;
    }
    tssi->faults = faults;
    *frame = make_frame(FAULT_EVENT_ID, faults, changed, 0, observed_ms);
    return true;
}

bool tssi_heartbeat(Tssi *tssi, uint32_t now_ms, uint8_t errors, TssiFrame *frame)
{
    // Unsigned subtraction handles rollover of the millisecond clock.
    if ((uint32_t)(now_ms - tssi->last_heartbeat_ms) < TSSI_HEARTBEAT_MS) {
        return false;
    }
    tssi->last_heartbeat_ms = now_ms;
    *frame = make_frame(HEARTBEAT_ID, tssi->faults, errors,
                        tssi->next_counter, now_ms);
    tssi->next_counter = tssi->next_counter == LAST_HEARTBEAT_COUNTER
        ? 0 : (uint8_t)(tssi->next_counter + 1u);
    return true;
}
