#include "uart_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "UART_MGR";

typedef struct {
    hil_uart_config_t config;
    bool initialized;
    uint32_t bytes_rx;
    uint32_t bytes_tx;
    uint32_t errors;
    hil_uart_rx_callback_t rx_callback;
    hil_uart_tx_complete_callback_t tx_complete_callback;
    QueueHandle_t rx_queue;
    QueueHandle_t tx_queue;
    TaskHandle_t rx_task_handle;
    TaskHandle_t tx_task_handle;
    SemaphoreHandle_t mutex;
} uart_instance_t;

static uart_instance_t uart_instances[MAX_UART_INSTANCES];

static void uart_rx_task(void *arg);
static void uart_tx_task(void *arg);
static esp_err_t send_uart_data_to_pc(uint8_t uart_num, const uint8_t *data, size_t length);

esp_err_t uart_manager_init(void)
{
    for (int i = 0; i < MAX_UART_INSTANCES; i++) {
        uart_instances[i].initialized = false;
        uart_instances[i].rx_callback = NULL;
        uart_instances[i].tx_complete_callback = NULL;
        uart_instances[i].rx_queue = NULL;
        uart_instances[i].tx_queue = NULL;
        uart_instances[i].rx_task_handle = NULL;
        uart_instances[i].tx_task_handle = NULL;
        uart_instances[i].bytes_rx = 0;
        uart_instances[i].bytes_tx = 0;
        uart_instances[i].errors = 0;
        
        uart_instances[i].mutex = xSemaphoreCreateMutex();
        if (uart_instances[i].mutex == NULL) {
            ESP_LOGE(TAG, "Failed to create mutex for UART %d", i);
            return ESP_ERR_NO_MEM;
        }
    }
    
    ESP_LOGI(TAG, "UART manager initialized");
    return ESP_OK;
}

esp_err_t uart_configure(const hil_uart_config_t *config)
{
    if (config == NULL || config->uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t uart_num = config->uart_num;
    uart_instance_t *instance = &uart_instances[uart_num];
    
    if (xSemaphoreTake(instance->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // If already initialized, clean up first
    if (instance->initialized) {
        uart_close(uart_num);
    }
    
    // Store configuration
    instance->config = *config;
    
    // Create ESP-IDF uart_config_t from our custom config
    uart_config_t esp_uart_config = {
        .baud_rate = config->baud_rate,
        .data_bits = config->data_bits,
        .parity = config->parity,
        .stop_bits = config->stop_bits,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    
    esp_err_t ret = uart_driver_install(uart_num, 
                                        UART_RX_BUFFER_SIZE * 2, 
                                        UART_TX_BUFFER_SIZE * 2,
                                        0, NULL, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install UART%d driver: %s", uart_num, esp_err_to_name(ret));
        xSemaphoreGive(instance->mutex);
        return ret;
    }
    
    ret = uart_param_config(uart_num, &esp_uart_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure UART%d: %s", uart_num, esp_err_to_name(ret));
        uart_driver_delete(uart_num);
        xSemaphoreGive(instance->mutex);
        return ret;
    }
    
    ret = uart_set_pin(uart_num, 
                       config->tx_pin, 
                       config->rx_pin, 
                       UART_PIN_NO_CHANGE, 
                       UART_PIN_NO_CHANGE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set UART%d pins: %s", uart_num, esp_err_to_name(ret));
        uart_driver_delete(uart_num);
        xSemaphoreGive(instance->mutex);
        return ret;
    }
    
    // Create queues
    instance->rx_queue = xQueueCreate(20, sizeof(hil_uart_rx_packet_t));
    instance->tx_queue = xQueueCreate(20, sizeof(hil_uart_tx_packet_t));
    
    if (instance->rx_queue == NULL || instance->tx_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create queues for UART%d", uart_num);
        uart_driver_delete(uart_num);
        xSemaphoreGive(instance->mutex);
        return ESP_ERR_NO_MEM;
    }
    
    // Create tasks
    BaseType_t task_ret;
    char task_name[16];
    
    snprintf(task_name, sizeof(task_name), "uart%d_rx_task", uart_num);
    task_ret = xTaskCreate(uart_rx_task, task_name, 3072, (void*)(uintptr_t)uart_num, 10, &instance->rx_task_handle);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create RX task for UART%d", uart_num);
        vQueueDelete(instance->rx_queue);
        vQueueDelete(instance->tx_queue);
        uart_driver_delete(uart_num);
        xSemaphoreGive(instance->mutex);
        return ESP_ERR_NO_MEM;
    }
    
    snprintf(task_name, sizeof(task_name), "uart%d_tx_task", uart_num);
    task_ret = xTaskCreate(uart_tx_task, task_name, 3072, (void*)(uintptr_t)uart_num, 10, &instance->tx_task_handle);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create TX task for UART%d", uart_num);
        vTaskDelete(instance->rx_task_handle);
        vQueueDelete(instance->rx_queue);
        vQueueDelete(instance->tx_queue);
        uart_driver_delete(uart_num);
        xSemaphoreGive(instance->mutex);
        return ESP_ERR_NO_MEM;
    }
    
    instance->initialized = true;
    instance->bytes_rx = 0;
    instance->bytes_tx = 0;
    instance->errors = 0;
    
    xSemaphoreGive(instance->mutex);
    
    ESP_LOGI(TAG, "UART%d configured: %lu bps, TX:%d, RX:%d", 
             uart_num, config->baud_rate, config->tx_pin, config->rx_pin);
    
    return ESP_OK;
}

esp_err_t uart_send(uint8_t uart_num, const uint8_t *data, size_t length, uint32_t timeout_ms)
{
    if (uart_num >= MAX_UART_INSTANCES || data == NULL || length == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    if (!instance->initialized || !instance->config.tx_enabled) {
        return ESP_ERR_INVALID_STATE;
    }
    
    hil_uart_tx_packet_t packet;
    packet.uart_num = uart_num;
    packet.length = length;
    packet.data = malloc(length);
    
    if (packet.data == NULL) {
        return ESP_ERR_NO_MEM;
    }
    
    memcpy(packet.data, data, length);
    
    if (xQueueSend(instance->tx_queue, &packet, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        free(packet.data);
        instance->errors++;
        return ESP_ERR_TIMEOUT;
    }
    
    return ESP_OK;
}

esp_err_t uart_register_rx_callback(uint8_t uart_num, hil_uart_rx_callback_t callback)
{
    if (uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    if (xSemaphoreTake(instance->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    instance->rx_callback = callback;
    xSemaphoreGive(instance->mutex);
    
    return ESP_OK;
}

esp_err_t uart_register_tx_complete_callback(uint8_t uart_num, hil_uart_tx_complete_callback_t callback)
{
    if (uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    if (xSemaphoreTake(instance->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    instance->tx_complete_callback = callback;
    xSemaphoreGive(instance->mutex);
    
    return ESP_OK;
}

esp_err_t uart_get_stats(uint8_t uart_num, uint32_t *bytes_rx, uint32_t *bytes_tx, uint32_t *errors)
{
    if (uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    if (xSemaphoreTake(instance->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (bytes_rx) *bytes_rx = instance->bytes_rx;
    if (bytes_tx) *bytes_tx = instance->bytes_tx;
    if (errors) *errors = instance->errors;
    
    xSemaphoreGive(instance->mutex);
    return ESP_OK;
}

esp_err_t uart_set_flow_control(uint8_t uart_num, bool enable, int8_t rts_pin, int8_t cts_pin)
{
    if (uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    if (!instance->initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    
    uart_hw_flowcontrol_t flow_ctrl = enable ? UART_HW_FLOWCTRL_CTS_RTS : UART_HW_FLOWCTRL_DISABLE;
    
    esp_err_t ret = uart_set_hw_flow_ctrl(uart_num, flow_ctrl, 0);
    if (ret == ESP_OK && enable) {
        ret = uart_set_pin(uart_num, 
                          instance->config.tx_pin,
                          instance->config.rx_pin,
                          rts_pin,
                          cts_pin);
    }
    
    return ret;
}

esp_err_t uart_close(uint8_t uart_num)
{
    if (uart_num >= MAX_UART_INSTANCES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uart_instance_t *instance = &uart_instances[uart_num];
    
    if (xSemaphoreTake(instance->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (!instance->initialized) {
        xSemaphoreGive(instance->mutex);
        return ESP_OK;
    }
    
    // Delete tasks
    if (instance->rx_task_handle) {
        vTaskDelete(instance->rx_task_handle);
        instance->rx_task_handle = NULL;
    }
    
    if (instance->tx_task_handle) {
        vTaskDelete(instance->tx_task_handle);
        instance->tx_task_handle = NULL;
    }
    
    // Delete queues
    if (instance->rx_queue) {
        vQueueDelete(instance->rx_queue);
        instance->rx_queue = NULL;
    }
    
    if (instance->tx_queue) {
        // Free any remaining packets in TX queue
        hil_uart_tx_packet_t packet;
        while (xQueueReceive(instance->tx_queue, &packet, 0) == pdTRUE) {
            free(packet.data);
        }
        vQueueDelete(instance->tx_queue);
        instance->tx_queue = NULL;
    }
    
    // Delete UART driver
    uart_driver_delete(uart_num);
    
    instance->initialized = false;
    instance->rx_callback = NULL;
    instance->tx_complete_callback = NULL;
    
    xSemaphoreGive(instance->mutex);
    
    ESP_LOGI(TAG, "UART%d closed", uart_num);
    return ESP_OK;
}

static void uart_rx_task(void *arg)
{
    uint8_t uart_num = (uint8_t)(uintptr_t)arg;
    uart_instance_t *instance = &uart_instances[uart_num];
    uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
    
    while (1) {
        int length = uart_read_bytes(uart_num, rx_buffer, sizeof(rx_buffer), pdMS_TO_TICKS(100));
        
        if (length > 0) {
            instance->bytes_rx += length;
            
            // Send to PC via communication manager
            send_uart_data_to_pc(uart_num, rx_buffer, length);
            
            // Call registered callback if any
            if (instance->rx_callback) {
                instance->rx_callback(uart_num, rx_buffer, length);
            }
            
            ESP_LOGD(TAG, "UART%d RX: %d bytes", uart_num, length);
        }
    }
}

static void uart_tx_task(void *arg)
{
    uint8_t uart_num = (uint8_t)(uintptr_t)arg;
    uart_instance_t *instance = &uart_instances[uart_num];
    hil_uart_tx_packet_t packet;
    
    while (1) {
        if (xQueueReceive(instance->tx_queue, &packet, portMAX_DELAY) == pdTRUE) {
            int written = uart_write_bytes(uart_num, (const char*)packet.data, packet.length);
            
            if (written == packet.length) {
                instance->bytes_tx += written;
                
                // Call TX complete callback if registered
                if (instance->tx_complete_callback) {
                    instance->tx_complete_callback(uart_num);
                }
                
                ESP_LOGD(TAG, "UART%d TX: %d bytes", uart_num, written);
            } else {
                instance->errors++;
                ESP_LOGW(TAG, "UART%d TX failed: wrote %d of %d bytes", uart_num, written, packet.length);
            }
            
            free(packet.data);
        }
    }
}

static esp_err_t send_uart_data_to_pc(uint8_t uart_num, const uint8_t *data, size_t length)
{
    // Send raw UART data to PC via JSON protocol
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "uart_data");
    cJSON_AddNumberToObject(root, "uart_num", uart_num);
    
    cJSON *data_array = cJSON_CreateArray();
    for (size_t i = 0; i < length && i < 64; i++) { // Limit to 64 bytes per message
        cJSON_AddItemToArray(data_array, cJSON_CreateNumber(data[i]));
    }
    cJSON_AddItemToObject(root, "data", data_array);
    cJSON_AddNumberToObject(root, "length", length);
    
    char *json_str = cJSON_PrintUnformatted(root);
    comm_send_json(json_str, 0);
    
    free(json_str);
    cJSON_Delete(root);
    
    return ESP_OK;
}