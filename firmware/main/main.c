#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "driver/uart.h"

#include "common_types.h"
#include "comm_manager.h"
#include "twai_manager.h"
#include "uart_manager.h"
#include "i2c_manager.h"
#include "spi_manager.h"
#include "gpio_manager.h"
#include "gps_proxy.h"
#include "imu_proxy.h"
#include "sd_proxy.h"
#include "logger.h"

static const char *TAG = "MAIN";

// Global queue handles
QueueHandle_t q_scenario_events;
QueueHandle_t q_twai_tx;
QueueHandle_t q_log;

void app_main(void)
{
    // Redirect logs to avoid interfering with JSON communication
    esp_log_level_set("*", ESP_LOG_ERROR); // Only show errors, not info/warnings

    ESP_LOGI(TAG, "ESP32 HIL/Emulator Starting...");
    ESP_LOGI(TAG, "Version: 2.0.0");

    ESP_LOGI(TAG, "Initial free heap: %lu bytes", esp_get_free_heap_size());

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create queues
    q_scenario_events = xQueueCreate(32, sizeof(scenario_event_t));
    q_twai_tx = xQueueCreate(64, sizeof(twai_frame_ext_t));
    q_log = xQueueCreate(256, sizeof(log_entry_t));

    if (!q_scenario_events || !q_twai_tx || !q_log)
    {
        ESP_LOGE(TAG, "Failed to create queues");
        return;
    }

    // Initialize logger first
    logger_init();
    ESP_LOGI(TAG, "Logger initialized");

    // Initialize communication manager (USB-UART)
    comm_manager_init();
    ESP_LOGI(TAG, "Communication manager initialized");

    // Initialize peripheral managers
    twai_manager_init();
    ESP_LOGI(TAG, "TWAI manager initialized");
    uart_manager_init();
    ESP_LOGI(TAG, "UART manager initialized");
    i2c_manager_init();
    ESP_LOGI(TAG, "I2C manager initialized");
    spi_manager_init();
    ESP_LOGI(TAG, "SPI manager initialized");
    gpio_manager_init();
    ESP_LOGI(TAG, "GPIO manager initialized");

    gps_proxy_init();
    ESP_LOGI(TAG, "GPS proxy initialized");

    imu_proxy_init();
    ESP_LOGI(TAG, "IMU emulator initialized");

    sd_proxy_init();
    ESP_LOGI(TAG, "SD card proxy initialized");

    ESP_LOGI(TAG, "System ready. Waiting for commands...");
    ESP_LOGI(TAG, "Free heap after init: %lu bytes", esp_get_free_heap_size());

    // Main loop - just monitor system health
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        ESP_LOGI(TAG, "Heartbeat - Free heap: %lu bytes", esp_get_free_heap_size());

        static uint32_t min_heap = UINT32_MAX;
        uint32_t current_heap = esp_get_free_heap_size();
        if (current_heap < min_heap)
        {
            min_heap = current_heap;
            ESP_LOGW(TAG, "New minimum heap: %lu bytes", min_heap);
        }
    }
}