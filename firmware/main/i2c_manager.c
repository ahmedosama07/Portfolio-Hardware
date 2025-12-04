#include "i2c_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "I2C_MGR";

typedef struct {
    hil_i2c_config_t config;
    bool initialized;
    hil_i2c_transaction_complete_callback_t transaction_callback;
    hil_i2c_slave_rx_callback_t slave_rx_callback;
    hil_i2c_slave_tx_request_callback_t slave_tx_callback;
    uint32_t bytes_tx;
    uint32_t bytes_rx;
    uint32_t errors;
    SemaphoreHandle_t mutex;
    TaskHandle_t slave_task_handle;
    uint8_t *slave_rx_buffer;
    uint8_t *slave_tx_buffer;
    size_t slave_tx_length;
} i2c_device_t;

static i2c_device_t i2c_devices[MAX_I2C_DEVICES];

static void i2c_slave_task(void *arg);
static esp_err_t send_i2c_data_to_pc(uint8_t device_id, uint8_t address, const uint8_t *data, 
                                     size_t length, bool is_tx, bool is_master);

esp_err_t i2c_manager_init(void)
{
    for (int i = 0; i < MAX_I2C_DEVICES; i++) {
        i2c_devices[i].initialized = false;
        i2c_devices[i].transaction_callback = NULL;
        i2c_devices[i].slave_rx_callback = NULL;
        i2c_devices[i].slave_tx_callback = NULL;
        i2c_devices[i].bytes_tx = 0;
        i2c_devices[i].bytes_rx = 0;
        i2c_devices[i].errors = 0;
        i2c_devices[i].slave_task_handle = NULL;
        i2c_devices[i].slave_rx_buffer = NULL;
        i2c_devices[i].slave_tx_buffer = NULL;
        i2c_devices[i].slave_tx_length = 0;
        
        i2c_devices[i].mutex = xSemaphoreCreateMutex();
        if (i2c_devices[i].mutex == NULL) {
            ESP_LOGE(TAG, "Failed to create mutex for I2C device %d", i);
            return ESP_ERR_NO_MEM;
        }
    }
    
    ESP_LOGI(TAG, "I2C manager initialized");
    return ESP_OK;
}

esp_err_t i2c_configure_device(uint8_t device_id, const hil_i2c_config_t *config)
{
    if (device_id >= MAX_I2C_DEVICES || config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Clean up if already initialized
    if (device->initialized) {
        i2c_close_device(device_id);
    }
    
    // Store configuration
    device->config = *config;
    
    if (config->mode == HIL_I2C_MODE_MASTER) {
        // Configure I2C master using old API
        i2c_config_t i2c_master_config = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = config->sda_pin,
            .scl_io_num = config->scl_pin,
            .sda_pullup_en = config->pullup_enabled,
            .scl_pullup_en = config->pullup_enabled,
            .master.clk_speed = config->clock_speed_hz,
        };
        
        esp_err_t ret = i2c_param_config(config->port_num, &i2c_master_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to configure I2C master %d: %s", device_id, esp_err_to_name(ret));
            xSemaphoreGive(device->mutex);
            return ret;
        }
        
        ret = i2c_driver_install(config->port_num, I2C_MODE_MASTER, 0, 0, 0);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to install I2C master driver %d: %s", device_id, esp_err_to_name(ret));
            xSemaphoreGive(device->mutex);
            return ret;
        }
    } else {
        // Configure I2C slave using old API with proper buffer sizes
        i2c_config_t i2c_slave_config = {
            .mode = I2C_MODE_SLAVE,
            .sda_io_num = config->sda_pin,
            .scl_io_num = config->scl_pin,
            .sda_pullup_en = config->pullup_enabled,
            .scl_pullup_en = config->pullup_enabled,
            .slave.addr_10bit_en = 0,
            .slave.slave_addr = config->slave_address,
        };
        
        esp_err_t ret = i2c_param_config(config->port_num, &i2c_slave_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to configure I2C slave %d: %s", device_id, esp_err_to_name(ret));
            xSemaphoreGive(device->mutex);
            return ret;
        }
        
        // Use minimum required buffer sizes for slave mode (512 bytes minimum)
        size_t rx_buffer = (config->rx_buffer_size < 512) ? 512 : config->rx_buffer_size;
        size_t tx_buffer = (config->tx_buffer_size < 512) ? 512 : config->tx_buffer_size;
        
        ret = i2c_driver_install(config->port_num, I2C_MODE_SLAVE, rx_buffer, tx_buffer, 0);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to install I2C slave driver %d: %s", device_id, esp_err_to_name(ret));
            xSemaphoreGive(device->mutex);
            return ret;
        }
        
        // Allocate buffers for our internal use
        device->slave_rx_buffer = malloc(I2C_BUFFER_SIZE);
        device->slave_tx_buffer = malloc(I2C_BUFFER_SIZE);
        
        if (device->slave_rx_buffer == NULL || device->slave_tx_buffer == NULL) {
            free(device->slave_rx_buffer);
            free(device->slave_tx_buffer);
            i2c_driver_delete(config->port_num);
            xSemaphoreGive(device->mutex);
            return ESP_ERR_NO_MEM;
        }
        
        // Set default TX buffer (zeros)
        memset(device->slave_tx_buffer, 0, I2C_BUFFER_SIZE);
        device->slave_tx_length = 6; // Default IMU data size
        
        // Create slave task
        BaseType_t task_ret;
        char task_name[16];
        snprintf(task_name, sizeof(task_name), "i2c_slave_%d", device_id);
        task_ret = xTaskCreate(i2c_slave_task, task_name, 3072, 
                              (void*)(uintptr_t)device_id, 10, &device->slave_task_handle);
        
        if (task_ret != pdPASS) {
            ESP_LOGE(TAG, "Failed to create I2C slave task for device %d", device_id);
            free(device->slave_rx_buffer);
            free(device->slave_tx_buffer);
            i2c_driver_delete(config->port_num);
            xSemaphoreGive(device->mutex);
            return ESP_ERR_NO_MEM;
        }
    }
    
    device->initialized = true;
    xSemaphoreGive(device->mutex);
    
    ESP_LOGI(TAG, "I2C device %d configured as %s", device_id, 
             config->mode == HIL_I2C_MODE_MASTER ? "master" : "slave");

    return ESP_OK;
}

esp_err_t i2c_master_transaction(uint8_t device_id, const hil_i2c_transaction_t *transaction)
{
    if (device_id >= MAX_I2C_DEVICES || transaction == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    if (!device->initialized || device->config.mode != HIL_I2C_MODE_MASTER) {
        return ESP_ERR_INVALID_STATE;
    }
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    esp_err_t ret = ESP_OK;
    uint8_t *read_buffer = NULL;
    
    if (transaction->read_length > 0) {
        read_buffer = malloc(transaction->read_length);
        if (read_buffer == NULL) {
            xSemaphoreGive(device->mutex);
            return ESP_ERR_NO_MEM;
        }
    }
    
    // Perform write operation if data to write
    if (transaction->write_length > 0 && transaction->write_data) {
        ret = i2c_master_write_to_device(device->config.port_num,
                                        transaction->address,
                                        transaction->write_data,
                                        transaction->write_length,
                                        pdMS_TO_TICKS(transaction->timeout_ms));
        
        if (ret == ESP_OK) {
            device->bytes_tx += transaction->write_length;
            
            // Send TX data to PC
            send_i2c_data_to_pc(device_id, transaction->address, 
                               transaction->write_data, transaction->write_length, 
                               true, true);
        }
    }
    
    // Perform read operation if requested
    if (ret == ESP_OK && transaction->read_length > 0) {
        ret = i2c_master_read_from_device(device->config.port_num,
                                         transaction->address,
                                         read_buffer,
                                         transaction->read_length,
                                         pdMS_TO_TICKS(transaction->timeout_ms));
        
        if (ret == ESP_OK) {
            device->bytes_rx += transaction->read_length;
            
            // Send RX data to PC
            send_i2c_data_to_pc(device_id, transaction->address, 
                               read_buffer, transaction->read_length, 
                               false, true);
            
            // Copy to provided buffer if available
            if (transaction->read_data && transaction->read_length > 0) {
                memcpy(transaction->read_data, read_buffer, transaction->read_length);
            }
            
            // Call callback if registered
            if (device->transaction_callback) {
                device->transaction_callback(device_id, read_buffer, transaction->read_length);
            }
        }
    }
    
    if (ret != ESP_OK) {
        device->errors++;
        ESP_LOGW(TAG, "I2C device %d transaction failed: %s", device_id, esp_err_to_name(ret));
    } else {
        ESP_LOGD(TAG, "I2C device %d transaction: W=%d, R=%d bytes", 
                 device_id, (int)transaction->write_length, (int)transaction->read_length);
    }
    
    free(read_buffer);
    xSemaphoreGive(device->mutex);
    return ret;
}

esp_err_t i2c_register_transaction_callback(uint8_t device_id, hil_i2c_transaction_complete_callback_t callback)
{
    if (device_id >= MAX_I2C_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    device->transaction_callback = callback;
    xSemaphoreGive(device->mutex);
    
    return ESP_OK;
}

esp_err_t i2c_configure_slave(uint8_t device_id, const hil_i2c_config_t *config,
                              hil_i2c_slave_rx_callback_t rx_callback,
                              hil_i2c_slave_tx_request_callback_t tx_callback)
{
    if (device_id >= MAX_I2C_DEVICES || config == NULL || config->mode != HIL_I2C_MODE_SLAVE) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Store callbacks
    device->slave_rx_callback = rx_callback;
    device->slave_tx_callback = tx_callback;
    
    xSemaphoreGive(device->mutex);
    
    // Configure the device
    return i2c_configure_device(device_id, config);
}

esp_err_t i2c_slave_set_tx_buffer(uint8_t device_id, const uint8_t *data, size_t length)
{
    if (device_id >= MAX_I2C_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (!device->initialized || device->config.mode != HIL_I2C_MODE_SLAVE) {
        xSemaphoreGive(device->mutex);
        return ESP_ERR_INVALID_STATE;
    }
    
    if (length > I2C_BUFFER_SIZE) {
        length = I2C_BUFFER_SIZE;
    }
    
    if (data != NULL && length > 0) {
        memcpy(device->slave_tx_buffer, data, length);
        device->slave_tx_length = length;
    }
    
    xSemaphoreGive(device->mutex);
    return ESP_OK;
}

esp_err_t i2c_get_stats(uint8_t device_id, uint32_t *bytes_tx, uint32_t *bytes_rx, uint32_t *errors)
{
    if (device_id >= MAX_I2C_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (bytes_tx) *bytes_tx = device->bytes_tx;
    if (bytes_rx) *bytes_rx = device->bytes_rx;
    if (errors) *errors = device->errors;
    
    xSemaphoreGive(device->mutex);
    return ESP_OK;
}

esp_err_t i2c_scan_bus(uint8_t device_id, uint8_t *addresses, size_t max_addresses, size_t *found_count)
{
    if (device_id >= MAX_I2C_DEVICES || addresses == NULL || found_count == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    if (!device->initialized || device->config.mode != HIL_I2C_MODE_MASTER) {
        return ESP_ERR_INVALID_STATE;
    }
    
    *found_count = 0;
    
    for (uint8_t addr = 1; addr < 127; addr++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        
        esp_err_t ret = i2c_master_cmd_begin(device->config.port_num, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            if (*found_count < max_addresses) {
                addresses[*found_count] = addr;
                (*found_count)++;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    
    ESP_LOGI(TAG, "I2C device %d scan found %d devices", device_id, (int)*found_count);
    return ESP_OK;
}

esp_err_t i2c_close_device(uint8_t device_id)
{
    if (device_id >= MAX_I2C_DEVICES) {
        return ESP_ERR_INVALID_ARG;
    }
    
    i2c_device_t *device = &i2c_devices[device_id];
    
    if (xSemaphoreTake(device->mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    if (!device->initialized) {
        xSemaphoreGive(device->mutex);
        return ESP_OK;
    }
    
    if (device->slave_task_handle) {
        vTaskDelete(device->slave_task_handle);
        device->slave_task_handle = NULL;
    }
    
    free(device->slave_rx_buffer);
    free(device->slave_tx_buffer);
    device->slave_rx_buffer = NULL;
    device->slave_tx_buffer = NULL;
    device->slave_tx_length = 0;
    
    i2c_driver_delete(device->config.port_num);
    
    device->initialized = false;
    device->transaction_callback = NULL;
    device->slave_rx_callback = NULL;
    device->slave_tx_callback = NULL;
    device->bytes_tx = 0;
    device->bytes_rx = 0;
    device->errors = 0;
    
    xSemaphoreGive(device->mutex);
    
    ESP_LOGI(TAG, "I2C device %d closed", device_id);
    return ESP_OK;
}

static void i2c_slave_task(void *arg)
{
    uint8_t device_id = (uint8_t)(uintptr_t)arg;
    i2c_device_t *device = &i2c_devices[device_id];
    
    while (1) {
        // Read from master
        int length = i2c_slave_read_buffer(device->config.port_num, 
                                          device->slave_rx_buffer, 
                                          I2C_BUFFER_SIZE, 
                                          pdMS_TO_TICKS(1000));
        
        if (length > 0) {
            device->bytes_rx += length;
            
            // Send RX data to PC
            send_i2c_data_to_pc(device_id, device->config.slave_address,
                               device->slave_rx_buffer, length,
                               false, false);
            
            // Call RX callback if registered
            if (device->slave_rx_callback) {
                device->slave_rx_callback(device_id, device->config.slave_address,
                                         device->slave_rx_buffer, length);
            }
            
            ESP_LOGD(TAG, "I2C slave %d received: %d bytes", device_id, length);
        }
        
        // Write to master (if data available)
        if (device->slave_tx_length > 0) {
            // Call TX callback if registered to get data
            if (device->slave_tx_callback) {
                device->slave_tx_callback(device_id, device->config.slave_address,
                                         device->slave_tx_buffer, &device->slave_tx_length);
            }
            
            if (device->slave_tx_length > 0) {
                i2c_slave_write_buffer(device->config.port_num, 
                                      device->slave_tx_buffer, 
                                      device->slave_tx_length, 
                                      pdMS_TO_TICKS(1000));
                
                device->bytes_tx += device->slave_tx_length;
                
                // Send TX data to PC
                send_i2c_data_to_pc(device_id, device->config.slave_address,
                                   device->slave_tx_buffer, device->slave_tx_length,
                                   true, false);
                
                ESP_LOGD(TAG, "I2C slave %d sent: %d bytes", device_id, (int)device->slave_tx_length);
            }
        }
    }
}

static esp_err_t send_i2c_data_to_pc(uint8_t device_id, uint8_t address, const uint8_t *data, 
                                     size_t length, bool is_tx, bool is_master)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "i2c_data");
    cJSON_AddNumberToObject(root, "device_id", device_id);
    cJSON_AddNumberToObject(root, "address", address);
    cJSON_AddBoolToObject(root, "is_tx", is_tx);
    cJSON_AddBoolToObject(root, "is_master", is_master);
    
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