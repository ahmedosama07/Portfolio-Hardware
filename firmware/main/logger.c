#include "logger.h"
#include "common_types.h"
#include "comm_manager.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "LOGGER";

static void logger_task(void *pvParameters);

void logger_init(void)
{
    xTaskCreate(logger_task, "logger_task", 3072, NULL, 4, NULL);
    ESP_LOGI(TAG, "Logger task started");
}

esp_err_t log_enqueue(const log_entry_t *entry)
{
    if (!entry) return ESP_ERR_INVALID_ARG;
    
    if (xQueueSend(q_log, entry, 0) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    return ESP_OK;
}

static void logger_task(void *pvParameters)
{
    log_entry_t entry;
    
    while (1) {
        if (xQueueReceive(q_log, &entry, pdMS_TO_TICKS(1000)) == pdTRUE) {
            // Process log entry (could write to file, send to GUI, etc.)
            const char *type_str[] = {"INFO", "WARN", "ERROR", "DATA"};
            ESP_LOGI(TAG, "[%lu] %s.%s: %d bytes", 
                     entry.timestamp_ms,
                     entry.device_id,
                     type_str[entry.log_type],
                     entry.data_len);
        }
    }
}