#include "scenario_engine.h"
#include "common_types.h"
#include "twai_manager.h"
#include "gps_emulator.h"
#include "imu_emulator.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "cJSON.h"

static const char *TAG = "SCENARIO";

static system_state_t current_state = SYS_STATE_IDLE;
static scenario_event_t *event_list = NULL;
static size_t event_count = 0;
static size_t max_events = 100;
static uint32_t scenario_start_time = 0;
static bool running = false;

static void scenario_task(void *pvParameters);

void scenario_engine_init(void)
{
    event_list = malloc(max_events * sizeof(scenario_event_t));
    if (!event_list) {
        ESP_LOGE(TAG, "Failed to allocate event list");
        return;
    }
    
    xTaskCreate(scenario_task, "scenario_task", 4096, NULL, 9, NULL);
    ESP_LOGI(TAG, "Scenario engine initialized");
}

esp_err_t scenario_engine_load_json(const char *json_str)
{
    if (!json_str) return ESP_ERR_INVALID_ARG;
    
    cJSON *root = cJSON_Parse(json_str);
    if (!root) {
        ESP_LOGE(TAG, "Failed to parse scenario JSON");
        return ESP_FAIL;
    }
    
    // Parse events
    cJSON *events = cJSON_GetObjectItem(root, "events");
    if (events && cJSON_IsArray(events)) {
        event_count = 0;
        int array_size = cJSON_GetArraySize(events);
        
        for (int i = 0; i < array_size && event_count < max_events; i++) {
            cJSON *event = cJSON_GetArrayItem(events, i);
            cJSON *time_ms = cJSON_GetObjectItem(event, "time_ms");
            cJSON *device_id = cJSON_GetObjectItem(event, "device_id");
            cJSON *action = cJSON_GetObjectItem(event, "action");
            
            if (time_ms && device_id && action) {
                event_list[event_count].time_ms = time_ms->valueint;
                strncpy(event_list[event_count].device_id, device_id->valuestring, MAX_DEVICE_ID_LEN - 1);
                strncpy(event_list[event_count].action, action->valuestring, MAX_ACTION_LEN - 1);
                event_count++;
            }
        }
        ESP_LOGI(TAG, "Loaded %d events", event_count);
    }
    
    // Parse devices and configure them
    cJSON *devices = cJSON_GetObjectItem(root, "devices");
    if (devices && cJSON_IsArray(devices)) {
        int device_count = cJSON_GetArraySize(devices);
        ESP_LOGI(TAG, "Found %d devices to configure", device_count);
        
        for (int i = 0; i < device_count; i++) {
            cJSON *device = cJSON_GetArrayItem(devices, i);
            cJSON *type = cJSON_GetObjectItem(device, "type");
            
            if (type && cJSON_IsString(type)) {
                const char *dev_type = type->valuestring;
                
                if (strcmp(dev_type, "gps_uart") == 0) {
                    cJSON *config = cJSON_GetObjectItem(device, "config");
                    if (config) {
                        cJSON *baud = cJSON_GetObjectItem(config, "baud");
                        if (baud) {
                            gps_config_t cfg = {
                                .uart_num = 1,
                                .baud_rate = baud->valueint,
                                .update_rate_ms = 1000,
                                .enabled = true
                            };
                            gps_emulator_configure(&cfg);
                        }
                    }
                }
            }
        }
    }
    
    cJSON_Delete(root);
    current_state = SYS_STATE_READY;
    return ESP_OK;
}

void scenario_engine_start(void)
{
    running = true;
    scenario_start_time = esp_timer_get_time() / 1000; // Convert to ms
    current_state = SYS_STATE_RUNNING;
    ESP_LOGI(TAG, "Scenario started");
}

void scenario_engine_stop(void)
{
    running = false;
    current_state = SYS_STATE_IDLE;
    ESP_LOGI(TAG, "Scenario stopped");
}

void scenario_engine_pause(void)
{
    if (current_state == SYS_STATE_RUNNING) {
        current_state = SYS_STATE_PAUSED;
        ESP_LOGI(TAG, "Scenario paused");
    }
}

void scenario_engine_resume(void)
{
    if (current_state == SYS_STATE_PAUSED) {
        current_state = SYS_STATE_RUNNING;
        ESP_LOGI(TAG, "Scenario resumed");
    }
}

static void scenario_task(void *pvParameters)
{
    size_t current_event = 0;
    
    while (1) {
        if (running && current_state == SYS_STATE_RUNNING && current_event < event_count) {
            uint32_t current_time = (esp_timer_get_time() / 1000) - scenario_start_time;
            
            if (current_time >= event_list[current_event].time_ms) {
                // Execute event
                const scenario_event_t *event = &event_list[current_event];
                ESP_LOGI(TAG, "Executing event %d: %s.%s @ %lu ms", 
                         current_event, event->device_id, event->action, current_time);
                
                // Post event to appropriate handler
                xQueueSend(q_scenario_events, event, 0);
                
                current_event++;
            }
        } else if (running && current_event >= event_count) {
            // Scenario completed
            ESP_LOGI(TAG, "Scenario completed");
            running = false;
            current_event = 0;
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}