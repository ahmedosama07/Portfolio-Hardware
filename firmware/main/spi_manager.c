#include "spi_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/spi_slave.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "SPI_MGR";

typedef enum {
    SPI_DEVICE_MODE_IDLE,
    SPI_DEVICE_MODE_MASTER,
    SPI_DEVICE_MODE_SLAVE
} spi_device_mode_t;

typedef struct {
    hil_spi_config_t config;
    spi_device_mode_t mode;
    bool initialized;
    spi_device_handle_t master_handle;
    spi_slave_transaction_t slave_trans;
    hil_spi_transaction_complete_callback_t transaction_callback;
    hil_spi_slave_rx_callback_t slave_rx_callback;
    uint32_t bytes_tx;
    uint32_t bytes_rx;
    uint32_t errors;
    SemaphoreHandle_t mutex;
    QueueHandle_t tx_queue;
    TaskHandle_t slave_task_handle;
    uint8_t *slave_rx_buffer;
    uint8_t *slave_tx_buffer;
} spi_device_t;

static spi_device_t spi_devices[MAX_SPI_DEVICES];

static void spi_slave_task(void *arg);
static esp_err_t send_spi_data_to_pc(uint8_t device_id, const uint8_t *data, size_t length, bool is_tx);

esp_err_t spi_manager_init(void)
{
    for (int i = 0; i < MAX_SPI_DEVICES; i++) {
        spi_devices[i].initialized = false;
        spi_devices[i].mode = SPI_DEVICE_MODE_IDLE;
        spi_devices[i].master_handle = NULL;
        spi_devices[i].transaction_callback = NULL;
        spi_devices[i].slave_rx_callback = NULL;
        spi_devices[i].bytes_tx = 0;
        spi_devices[i].bytes_rx = 0;
        spi_devices[i].errors = 0;
        spi_devices[i].tx_queue = NULL;
        spi_devices[i].slave_task_handle = NULL;
        spi_devices[i].slave_rx_buffer = NULL;
        spi_devices[i].slave_tx_buffer = NULL;
        
        spi_devices[i].mutex = xSemaphoreCreateMutex();
        if (spi_devices[i].mutex == NULL) {
            ESP_LOGE(TAG, "Failed to create mutex for SPI device %d", i);
            return ESP_ERR_NO_MEM;
        }
    }
    
    ESP_LOGI(TAG, "SPI manager initialized");
    return ESP_OK;
}

esp_err_t spi_configure_device(uint8_t device_id, const hil_spi_config_t *config)
{
    if (device_id >= MAX_SPI_DEVICES || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Clean up if already initialized
    if (device->initialized) {
        spi_close_device(device_id);
    }
    
    // Store configuration
    device->config = *config;
    device->mode = SPI_DEVICE_MODE_MASTER;
    
    // Configure SPI bus
    spi_bus_config_t bus_config = {
        .mosi_io_num = config->mosi_pin,
        .miso_io_num = config->miso_pin,
        .sclk_io_num = config->sclk_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SPI_BUFFER_SIZE,
    };
    
    spi_host_device_t host = (config->host == HIL_SPI_HOST_VSPI) ? SPI2_HOST : SPI3_HOST;
    
    esp_err_t ret = spi_bus_initialize(host, &bus_config, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPI bus for device %d: %s", device_id, esp_err_to_name(ret));
        xSemaphoreGive(device->mutex);
        return ret;
    }
    
    // Configure SPI device
    spi_device_interface_config_t dev_config = {
        .command_bits = 0,
        .address_bits = 0,
        .dummy_bits = 0,
        .mode = config->mode,
        .duty_cycle_pos = 128,
        .cs_ena_pretrans = 0,
        .cs_ena_posttrans = 0,
        .clock_speed_hz = config->clock_speed_hz,
        .input_delay_ns = 0,
        .spics_io_num = config->cs_pin,
        .flags = 0,
        .queue_size = 3,
        .pre_cb = NULL,
        .post_cb = NULL
    };
    
    ret = spi_bus_add_device(host, &dev_config, &device->master_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add SPI device %d: %s", device_id, esp_err_to_name(ret));
        spi_bus_free(host);
        xSemaphoreGive(device->mutex);
        return ret;
    }
    
    device->initialized = true;
    device->tx_queue = xQueueCreate(10, sizeof(hil_spi_transaction_t));

    xSemaphoreGive(device->mutex);
    
    ESP_LOGI(TAG, "SPI device %d configured as master: %lu Hz, mode %d", 
             device_id, config->clock_speed_hz, config->mode);
    
    return ESP_OK;
}

esp_err_t spi_perform_transaction(uint8_t device_id, const hil_spi_transaction_t *transaction)
{
    if (device_id >= MAX_SPI_DEVICES || transaction == NULL || 
        transaction->length == 0 || transaction->length > SPI_BUFFER_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    if (!device->initialized || device->mode != SPI_DEVICE_MODE_MASTER) {
        return ESP_ERR_INVALID_STATE;
    }
    
    spi_transaction_t spi_trans = {
        .flags = 0,
        .cmd = 0,
        .addr = 0,
        .length = transaction->length * 8, // Convert bytes to bits
        .rxlength = transaction->length * 8,
        .user = NULL,
        .tx_buffer = transaction->tx_data,
        .rx_buffer = malloc(transaction->length)
    };
    
    if (spi_trans.rx_buffer == NULL) {
        return ESP_ERR_NO_MEM;
    }
    
    esp_err_t ret = spi_device_transmit(device->master_handle, &spi_trans);
    
    if (ret == ESP_OK) {
        device->bytes_tx += transaction->length;
        device->bytes_rx += transaction->length;
        
        // Send received data to PC
        send_spi_data_to_pc(device_id, (uint8_t*)spi_trans.rx_buffer, transaction->length, false);
        
        // Call callback if registered
        if (device->transaction_callback) {
            device->transaction_callback(device_id, (uint8_t*)spi_trans.rx_buffer, transaction->length);
        }
        
        ESP_LOGD(TAG, "SPI device %d transaction: %d bytes", device_id, transaction->length);
    } else {
        device->errors++;
        ESP_LOGW(TAG, "SPI device %d transaction failed: %s", device_id, esp_err_to_name(ret));
    }
    
    free(spi_trans.rx_buffer);
    return ret;
}

esp_err_t spi_register_transaction_callback(uint8_t device_id, hil_spi_transaction_complete_callback_t callback)
{
    if (device_id >= MAX_SPI_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    device->transaction_callback = callback;
    xSemaphoreGive(device->mutex);
    
    return ESP_OK;
}

esp_err_t spi_configure_slave(uint8_t device_id, const hil_spi_config_t *config, hil_spi_slave_rx_callback_t rx_callback)
{
    if (device_id >= MAX_SPI_DEVICES || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Clean up if already initialized
    if (device->initialized) {
        spi_close_device(device_id);
    }
    
    // Store configuration
    device->config = *config;
    device->mode = SPI_DEVICE_MODE_SLAVE;
    device->slave_rx_callback = rx_callback;
    
    // Allocate buffers
    device->slave_rx_buffer = malloc(SPI_BUFFER_SIZE);
    device->slave_tx_buffer = malloc(SPI_BUFFER_SIZE);
    
    if (device->slave_rx_buffer == NULL || device->slave_tx_buffer == NULL) {
        free(device->slave_rx_buffer);
        free(device->slave_tx_buffer);
        xSemaphoreGive(device->mutex);
        return ESP_ERR_NO_MEM;
    }
    
    memset(device->slave_rx_buffer, 0, SPI_BUFFER_SIZE);
    memset(device->slave_tx_buffer, 0, SPI_BUFFER_SIZE);
    
    // Configure SPI slave
    spi_slave_interface_config_t slave_config = {
        .mode = config->mode,
        .spics_io_num = config->cs_pin,
        .queue_size = 3,
        .flags = 0,
        .post_setup_cb = NULL,
        .post_trans_cb = NULL
    };
    
    spi_bus_config_t bus_config = {
        .mosi_io_num = config->mosi_pin,
        .miso_io_num = config->miso_pin,
        .sclk_io_num = config->sclk_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SPI_BUFFER_SIZE,
    };
    
    spi_host_device_t host = (config->host == HIL_SPI_HOST_VSPI) ? SPI2_HOST : SPI3_HOST;
    
    esp_err_t ret = spi_slave_initialize(host, &bus_config, &slave_config, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SPI slave %d: %s", device_id, esp_err_to_name(ret));
        free(device->slave_rx_buffer);
        free(device->slave_tx_buffer);
        xSemaphoreGive(device->mutex);
        return ret;
    }
    
    // Initialize slave transaction
    memset(&device->slave_trans, 0, sizeof(spi_slave_transaction_t));
    device->slave_trans.length = SPI_BUFFER_SIZE * 8;
    device->slave_trans.rx_buffer = device->slave_rx_buffer;
    device->slave_trans.tx_buffer = device->slave_tx_buffer;
    
    // Create slave task
    BaseType_t task_ret;
    char task_name[16];
    snprintf(task_name, sizeof(task_name), "spi_slave_%d", device_id);
    task_ret = xTaskCreate(spi_slave_task, task_name, 3072, (void*)(uintptr_t)device_id, 10, &device->slave_task_handle);
    
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create SPI slave task for device %d", device_id);
        spi_slave_free(host);
        free(device->slave_rx_buffer);
        free(device->slave_tx_buffer);
        xSemaphoreGive(device->mutex);
        return ESP_ERR_NO_MEM;
    }
    
    device->initialized = true;
    device->tx_queue = xQueueCreate(10, sizeof(hil_spi_transaction_t));

    xSemaphoreGive(device->mutex);
    
    ESP_LOGI(TAG, "SPI device %d configured as slave", device_id);
    return ESP_OK;
}

esp_err_t spi_slave_send(uint8_t device_id, const uint8_t *data, size_t length)
{
    if (device_id >= MAX_SPI_DEVICES || data == NULL || length > SPI_BUFFER_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    if (!device->initialized || device->mode != SPI_DEVICE_MODE_SLAVE) {
        return ESP_ERR_INVALID_STATE;
    }
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Copy data to TX buffer
    memcpy(device->slave_tx_buffer, data, length);
    device->slave_trans.length = length * 8;
    device->bytes_tx += length;
    
    xSemaphoreGive(device->mutex);
    
    ESP_LOGD(TAG, "SPI slave %d TX buffer loaded: %d bytes", device_id, length);
    return ESP_OK;
}

esp_err_t spi_get_stats(uint8_t device_id, uint32_t *bytes_tx, uint32_t *bytes_rx, uint32_t *errors)
{
    if (device_id >= MAX_SPI_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (bytes_tx) *bytes_tx = device->bytes_tx;
    if (bytes_rx) *bytes_rx = device->bytes_rx;
    if (errors) *errors = device->errors;
    
    xSemaphoreGive(device->mutex);
    return ESP_OK;
}

esp_err_t spi_close_device(uint8_t device_id)
{
    if (device_id >= MAX_SPI_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    spi_device_t *device = &spi_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (!device->initialized) {
        xSemaphoreGive(device->mutex);
        return ESP_OK;
    }
    
    if (device->mode == SPI_DEVICE_MODE_MASTER) {
        if (device->master_handle) {
            spi_host_device_t host = (device->config.host == HIL_SPI_HOST_HSPI) ? SPI2_HOST : SPI3_HOST;
            spi_bus_remove_device(device->master_handle);
            spi_bus_free(host);
            device->master_handle = NULL;
        }
    } else if (device->mode == SPI_DEVICE_MODE_SLAVE) {
        if (device->slave_task_handle) {
            vTaskDelete(device->slave_task_handle);
            device->slave_task_handle = NULL;
        }

        spi_host_device_t host = (device->config.host == HIL_SPI_HOST_VSPI) ? SPI2_HOST : SPI3_HOST;
        spi_slave_free(host);
        
        free(device->slave_rx_buffer);
        free(device->slave_tx_buffer);
        device->slave_rx_buffer = NULL;
        device->slave_tx_buffer = NULL;
    }
    
    if (device->tx_queue) {
        vQueueDelete(device->tx_queue);
        device->tx_queue = NULL;
    }
    
    device->initialized = false;
    device->mode = SPI_DEVICE_MODE_IDLE;
    device->transaction_callback = NULL;
    device->slave_rx_callback = NULL;
    device->bytes_tx = 0;
    device->bytes_rx = 0;
    device->errors = 0;
    
    xSemaphoreGive(device->mutex);
    
    ESP_LOGI(TAG, "SPI device %d closed", device_id);
    return ESP_OK;
}

static void spi_slave_task(void *arg)
{
    uint8_t device_id = (uint8_t)(uintptr_t)arg;
    spi_device_t *device = &spi_devices[device_id];
    
    while (1) {
        // Wait for transaction from master
        esp_err_t ret = spi_slave_transmit(SPI2_HOST, &device->slave_trans, portMAX_DELAY);
        
        if (ret == ESP_OK) {
            size_t rx_length = device->slave_trans.length / 8;
            
            if (rx_length > 0) {
                device->bytes_rx += rx_length;
                
                // Send received data to PC
                send_spi_data_to_pc(device_id, device->slave_rx_buffer, rx_length, false);
                
                // Call RX callback if registered
                if (device->slave_rx_callback) {
                    device->slave_rx_callback(device_id, device->slave_rx_buffer, rx_length);
                }
                
                ESP_LOGD(TAG, "SPI slave %d received: %d bytes", device_id, rx_length);
            }
        } else {
            device->errors++;
            ESP_LOGW(TAG, "SPI slave %d transaction failed: %s", device_id, esp_err_to_name(ret));
        }
    }
}

static esp_err_t send_spi_data_to_pc(uint8_t device_id, const uint8_t *data, size_t length, bool is_tx)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "spi_data");
    cJSON_AddNumberToObject(root, "device_id", device_id);
    cJSON_AddBoolToObject(root, "is_tx", is_tx);
    
    cJSON *data_array = cJSON_CreateArray();
    for (size_t i = 0; i < length && i < 64; i++) {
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