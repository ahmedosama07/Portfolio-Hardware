#include "twai_manager.h"
#include "common_types.h"
#include "comm_manager.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/twai.h"
#include "esp_log.h"
#include "cJSON.h"

static const char *TAG = "TWAI_MGR";

// GPIO pins for TWAI - ADJUST THESE FOR YOUR ESP32 BOARD!
#define TWAI_TX_PIN GPIO_NUM_5
#define TWAI_RX_PIN GPIO_NUM_4

static bool twai_initialized = false;
static bool twai_enabled = false;

static void twai_rx_task(void *pvParameters);
static void twai_tx_task(void *pvParameters);

esp_err_t twai_manager_init(void)
{
    // Default configuration: 500 kbps
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(TWAI_TX_PIN, TWAI_RX_PIN, TWAI_MODE_NORMAL);
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    // Install TWAI driver
    esp_err_t ret = twai_driver_install(&g_config, &t_config, &f_config);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to install TWAI driver: %s", esp_err_to_name(ret));
        return ret;
    }

    // Start TWAI driver
    ret = twai_start();
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to start TWAI: %s", esp_err_to_name(ret));
        twai_driver_uninstall();
        return ret;
    }

    twai_initialized = true;
    twai_enabled = true;

    // Create TX and RX tasks
    xTaskCreate(twai_rx_task, "twai_rx_task", 3072, NULL, 12, NULL);
    xTaskCreate(twai_tx_task, "twai_tx_task", 3072, NULL, 12, NULL);

    ESP_LOGI(TAG, "TWAI initialized @ 500 kbps on TX:%d RX:%d", TWAI_TX_PIN, TWAI_RX_PIN);
    return ESP_OK;
}

esp_err_t twai_manager_send_frame(const twai_frame_ext_t *frame)
{
    if (!twai_initialized || !frame)
    {
        return ESP_ERR_INVALID_STATE;
    }

    // Send to queue for transmission
    if (xQueueSend(q_twai_tx, frame, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        ESP_LOGW(TAG, "TX queue full, frame dropped");
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

esp_err_t twai_manager_configure(uint32_t bitrate, bool enable_rx, bool enable_tx)
{
    ESP_LOGI(TAG, "Reconfigure requested: %lu bps, RX:%d TX:%d", bitrate, enable_rx, enable_tx);

    if (twai_initialized)
    {
        twai_stop();
        twai_driver_uninstall();
        twai_initialized = false;
    }

    // Reinstall with new config - use compound literal initialization
    twai_timing_config_t t_config;

    switch (bitrate)
    {
    case 125000:
        t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_125KBITS();
        break;
    case 250000:
        t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_250KBITS();
        break;
    case 500000:
        t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();
        break;
    case 1000000:
        t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_1MBITS();
        break;
    default:
        ESP_LOGW(TAG, "Unsupported bitrate, using 500k");
        t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();
        break;
    }

    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(TWAI_TX_PIN, TWAI_RX_PIN, TWAI_MODE_NORMAL);
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t ret = twai_driver_install(&g_config, &t_config, &f_config);
    if (ret == ESP_OK)
    {
        ret = twai_start();
        twai_initialized = (ret == ESP_OK);
        twai_enabled = enable_rx || enable_tx;
    }

    return ret;
}

static void twai_rx_task(void *pvParameters)
{
    twai_message_t rx_msg;

    while (1)
    {
        if (twai_enabled && twai_receive(&rx_msg, pdMS_TO_TICKS(100)) == ESP_OK)
        {
            // Add a small delay to prevent overwhelming the serial port
            vTaskDelay(pdMS_TO_TICKS(10));
            
            // Log received frame
            ESP_LOGI(TAG, "RX: ID=0x%lx DLC=%d EXT=%d RTR=%d",
                     rx_msg.identifier, rx_msg.data_length_code,
                     rx_msg.extd, rx_msg.rtr);

            // Forward to GUI if needed
            cJSON *frame = cJSON_CreateObject();
            cJSON_AddStringToObject(frame, "type", "twai_rx");
            cJSON_AddNumberToObject(frame, "id", rx_msg.identifier);
            cJSON_AddNumberToObject(frame, "dlc", rx_msg.data_length_code);
            cJSON_AddBoolToObject(frame, "extended", rx_msg.extd);
            cJSON_AddBoolToObject(frame, "rtr", rx_msg.rtr);

            cJSON *data_array = cJSON_CreateArray();
            for (int i = 0; i < rx_msg.data_length_code; i++)
            {
                cJSON_AddItemToArray(data_array, cJSON_CreateNumber(rx_msg.data[i]));
            }
            cJSON_AddItemToObject(frame, "data", data_array);

            char *json_str = cJSON_PrintUnformatted(frame);
            comm_send_json(json_str, 0);
            free(json_str);
            cJSON_Delete(frame);
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void twai_tx_task(void *pvParameters)
{
    twai_frame_ext_t frame;

    while (1)
    {
        if (xQueueReceive(q_twai_tx, &frame, pdMS_TO_TICKS(100)) == pdTRUE)
        {
            if (!twai_enabled)
                continue;

            twai_message_t tx_msg = {
                .identifier = frame.id,
                .data_length_code = frame.dlc,
                .extd = frame.extended,
                .rtr = frame.rtr,
                .ss = 0,
                .self = 0,
                .dlc_non_comp = 0};

            memcpy(tx_msg.data, frame.data, frame.dlc);

            esp_err_t ret = twai_transmit(&tx_msg, pdMS_TO_TICKS(100));
            if (ret == ESP_OK)
            {
                ESP_LOGD(TAG, "TX: ID=0x%lx DLC=%d", frame.id, frame.dlc);
            }
            else
            {
                ESP_LOGW(TAG, "TX failed: %s", esp_err_to_name(ret));
            }
        }
    }
}

