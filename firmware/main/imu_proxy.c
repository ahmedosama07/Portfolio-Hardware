#include "imu_proxy.h"
#include "i2c_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "IMU_PROXY";

static bool imu_proxy_running = false;
static uint8_t imu_i2c_port = 0;
static uint8_t imu_i2c_address = 0x68; // Default MPU6050 address
static uint32_t imu_clock_speed = 100000;
static uint32_t transaction_count = 0;

// Default IMU data (accel and gyro values)
static uint8_t imu_default_data[6] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// I2C slave callbacks
static void imu_i2c_slave_rx_callback(uint8_t device_id, uint8_t address, const uint8_t *data, size_t length);
static void imu_i2c_slave_tx_callback(uint8_t device_id, uint8_t address, uint8_t *buffer, size_t *length);

esp_err_t imu_proxy_init(void)
{
    // Configure I2C as slave for IMU emulation
    hil_i2c_config_t i2c_config = {
        .mode = HIL_I2C_MODE_SLAVE,
        .port_num = imu_i2c_port,
        .sda_pin = 18,
        .scl_pin = 19,
        .clock_speed_hz = imu_clock_speed,
        .slave_address = imu_i2c_address,
        .pullup_enabled = true,
        .rx_buffer_size = I2C_BUFFER_SIZE,
        .tx_buffer_size = I2C_BUFFER_SIZE,
    };
    
    esp_err_t ret = i2c_configure_slave(0, &i2c_config, 
                                        imu_i2c_slave_rx_callback,
                                        imu_i2c_slave_tx_callback);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure IMU I2C slave: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Set default IMU data
    i2c_slave_set_tx_buffer(0, imu_default_data, sizeof(imu_default_data));
    
    ESP_LOGI(TAG, "IMU proxy initialized as I2C slave @ 0x%02X on port %d", imu_i2c_address, imu_i2c_port);
    return ESP_OK;
}

esp_err_t imu_proxy_start(void)
{
    imu_proxy_running = true;
    ESP_LOGI(TAG, "IMU proxy started");
    return ESP_OK;
}

esp_err_t imu_proxy_stop(void)
{
    imu_proxy_running = false;
    ESP_LOGI(TAG, "IMU proxy stopped");
    return ESP_OK;
}

bool imu_proxy_is_running(void)
{
    return imu_proxy_running;
}

esp_err_t imu_proxy_configure_i2c(uint8_t i2c_port, uint8_t address, uint32_t clock_speed)
{
    if (i2c_port > 1 || address == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Close existing I2C if running
    if (imu_proxy_running) {
        imu_proxy_stop();
    }
    
    i2c_close_device(0);
    
    imu_i2c_port = i2c_port;
    imu_i2c_address = address;
    imu_clock_speed = clock_speed;
    
    // Reconfigure I2C
    hil_i2c_config_t i2c_config = {
        .mode = HIL_I2C_MODE_SLAVE,
        .port_num = imu_i2c_port,
        .sda_pin = (i2c_port == 0) ? 18 : 25,
        .scl_pin = (i2c_port == 0) ? 19 : 26,
        .clock_speed_hz = imu_clock_speed,
        .slave_address = imu_i2c_address,
        .pullup_enabled = true,
        .rx_buffer_size = I2C_BUFFER_SIZE,
        .tx_buffer_size = I2C_BUFFER_SIZE,
    };
    
    esp_err_t ret = i2c_configure_slave(0, &i2c_config, 
                                        imu_i2c_slave_rx_callback,
                                        imu_i2c_slave_tx_callback);
    
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "IMU proxy reconfigured: port=%d, addr=0x%02X, speed=%lu", 
                 i2c_port, address, clock_speed);
    }
    
    return ret;
}

esp_err_t imu_proxy_get_stats(uint32_t *transactions, uint32_t *bytes_rx, uint32_t *bytes_tx)
{
    uint32_t i2c_rx, i2c_tx, i2c_errors;
    i2c_get_stats(0, &i2c_tx, &i2c_rx, &i2c_errors);
    
    if (transactions) *transactions = transaction_count;
    if (bytes_rx) *bytes_rx = i2c_rx;
    if (bytes_tx) *bytes_tx = i2c_tx;
    
    return ESP_OK;
}

esp_err_t imu_proxy_set_data(const uint8_t *data, size_t length)
{
    if (length > 6) {
        length = 6; // Limit to typical IMU data size
    }
    
    if (data != NULL && length > 0) {
        memcpy(imu_default_data, data, length);
        return i2c_slave_set_tx_buffer(0, imu_default_data, length);
    }
    
    return ESP_ERR_INVALID_ARG;
}

static void imu_i2c_slave_rx_callback(uint8_t device_id, uint8_t address, const uint8_t *data, size_t length)
{
    if (!imu_proxy_running) {
        return;
    }
    
    transaction_count++;
    
    // Send received command to PC
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "imu_i2c_command");
    cJSON_AddNumberToObject(root, "device_id", device_id);
    cJSON_AddNumberToObject(root, "address", address);
    cJSON_AddNumberToObject(root, "length", length);
    
    if (length > 0) {
        cJSON_AddNumberToObject(root, "register", data[0]);
        
        cJSON *data_array = cJSON_CreateArray();
        for (size_t i = 0; i < length && i < 16; i++) {
            cJSON_AddItemToArray(data_array, cJSON_CreateNumber(data[i]));
        }
        cJSON_AddItemToObject(root, "data", data_array);
    }
    
    char *json_str = cJSON_PrintUnformatted(root);
    comm_send_json(json_str, 0);
    
    free(json_str);
    cJSON_Delete(root);
    
    ESP_LOGD(TAG, "IMU slave RX: %d bytes, first byte: 0x%02X", (int)length, length > 0 ? data[0] : 0);
}

static void imu_i2c_slave_tx_callback(uint8_t device_id, uint8_t address, uint8_t *buffer, size_t *length)
{
    if (!imu_proxy_running) {
        *length = 0;
        return;
    }
    
    // Return default IMU data
    *length = sizeof(imu_default_data);
    memcpy(buffer, imu_default_data, *length);
    
    ESP_LOGD(TAG, "IMU slave TX: %d bytes", (int)*length);
}