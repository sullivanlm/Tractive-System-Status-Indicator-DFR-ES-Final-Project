#include "tssi.h"

#include <inttypes.h>
#include <stdio.h>

static void print_frame(uint32_t now_ms, const char *kind, const TssiFrame *frame)
{
    printf("%5" PRIu32 " ms  %-12s ID 0x%03X  data", now_ms, kind,
           (unsigned)frame->id);
    for (unsigned i = 0; i < TSSI_FRAME_SIZE; ++i) {
        printf(" %02X", (unsigned)frame->data[i]);
    }
    putchar('\n');
}

int main(void)
{
    Tssi tssi;
    TssiFrame frame;
    tssi_init(&tssi, 0, false, false);

    puts("TSSI simulation. Both inputs start healthy.");
    for (uint32_t now_ms = 0; now_ms <= 10000; now_ms += 100) {
        bool bms_fault = now_ms >= 2400 && now_ms < 4200;
        bool imd_fault = now_ms >= 3500 && now_ms < 4200;

        if (tssi_update_faults(&tssi, now_ms, bms_fault, imd_fault, &frame)) {
            print_frame(now_ms, "Fault change", &frame);
        }
        if (tssi_heartbeat(&tssi, now_ms, 0, &frame)) {
            print_frame(now_ms, "Heartbeat", &frame);
        }
    }
    return 0;
}
