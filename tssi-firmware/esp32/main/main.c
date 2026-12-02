#include <string.h>

#include "driver/twai.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "tssi.h"

enum {
    CAN_TX_ERROR = 1u << 0,
    FAULT_INPUTS_UNAVAILABLE = 1u << 7,
    WATCHDOG_TIMEOUT_MS = 5000
};

static const char *const TAG = "tssi";

#if CONFIG_TSSI_CAN_125KBPS
static const twai_timing_config_t CAN_TIMING = TWAI_TIMING_CONFIG_125KBITS();
#elif CONFIG_TSSI_CAN_250KBPS
static const twai_timing_config_t CAN_TIMING = TWAI_TIMING_CONFIG_250KBITS();
#elif CONFIG_TSSI_CAN_1MBPS
static const twai_timing_config_t CAN_TIMING = TWAI_TIMING_CONFIG_1MBITS();
#else
static const twai_timing_config_t CAN_TIMING = TWAI_TIMING_CONFIG_500KBITS();
#endif

static uint32_t uptime_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void app_main(void)
{
    // ESP-IDF starts the task watchdog with CPU 0's idle task enrolled.
    const esp_task_wdt_config_t watchdog = {
        .timeout_ms = WATCHDOG_TIMEOUT_MS,
        .idle_core_mask = 1u,
        .trigger_panic = true
    };
    ESP_ERROR_CHECK(esp_task_wdt_reconfigure(&watchdog));
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    twai_general_config_t general =
        TWAI_GENERAL_CONFIG_DEFAULT(GPIO_NUM_1, GPIO_NUM_3, TWAI_MODE_NORMAL);
    general.tx_queue_len = 0;
    general.alerts_enabled = TWAI_ALERT_TX_SUCCESS | TWAI_ALERT_TX_FAILED |
                             TWAI_ALERT_BUS_OFF | TWAI_ALERT_BUS_RECOVERED;
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    twai_handle_t can;
    ESP_ERROR_CHECK(twai_driver_install_v2(&general, &CAN_TIMING, &filter, &can));
    ESP_ERROR_CHECK(twai_start_v2(can));

    Tssi tssi;
    TssiFrame heartbeat;
    tssi_init(&tssi, uptime_ms(), false, false);
    bool recovering = false;
    uint8_t errors = FAULT_INPUTS_UNAVAILABLE;
    ESP_LOGI(TAG, "Bench heartbeat ID 0x%03X; BMS and IMD inputs unavailable",
             CONFIG_TSSI_HEARTBEAT_ID);

    while (true) {
        uint32_t alerts = 0;
        twai_read_alerts_v2(can, &alerts, 0);
        if (alerts & TWAI_ALERT_TX_SUCCESS) {
            errors &= (uint8_t)~CAN_TX_ERROR;
        }
        if (alerts & TWAI_ALERT_TX_FAILED) {
            errors |= CAN_TX_ERROR;
            ESP_LOGW(TAG, "CAN heartbeat transmission failed");
        }
        if (alerts & TWAI_ALERT_BUS_OFF) {
            errors |= CAN_TX_ERROR;
            recovering = true;
            ESP_LOGW(TAG, "CAN bus off; starting recovery");
            ESP_ERROR_CHECK(twai_initiate_recovery_v2(can));
        }
        if (alerts & TWAI_ALERT_BUS_RECOVERED) {
            ESP_ERROR_CHECK(twai_start_v2(can));
            recovering = false;
            ESP_LOGI(TAG, "CAN bus recovered");
        }

        // This milestone only transmits. Discard any received CAN frames.
        twai_clear_receive_queue_v2(can);

        if (tssi_heartbeat(&tssi, uptime_ms(), errors, &heartbeat) && !recovering) {
            twai_message_t message = {
                .identifier = CONFIG_TSSI_HEARTBEAT_ID,
                .data_length_code = TSSI_FRAME_SIZE,
                .ss = 1
            };
            memcpy(message.data, heartbeat.data, sizeof(heartbeat.data));
            esp_err_t result = twai_transmit_v2(can, &message, 0);
            if (result != ESP_OK) {
                errors |= CAN_TX_ERROR;
                ESP_LOGW(TAG, "Could not start CAN transmission: %s",
                         esp_err_to_name(result));
            }
        }
        ESP_ERROR_CHECK(esp_task_wdt_reset());
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
