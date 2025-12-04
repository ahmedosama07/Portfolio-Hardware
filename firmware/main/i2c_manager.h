#ifndef I2C_MANAGER_H
#define I2C_MANAGER_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_I2C_DEVICES 2
#define I2C_BUFFER_SIZE 512

typedef enum {
    HIL_I2C_MODE_MASTER,
    HIL_I2C_MODE_SLAVE
} hil_i2c_mode_t;

typedef struct {
    hil_i2c_mode_t mode;
    uint8_t port_num;
    uint8_t sda_pin;
    uint8_t scl_pin;
    uint32_t clock_speed_hz;
    uint8_t slave_address;
    bool pullup_enabled;
    size_t rx_buffer_size;
    size_t tx_buffer_size;
} hil_i2c_config_t;

typedef struct {
    uint8_t device_id;
    uint8_t address;
    uint8_t *write_data;
    size_t write_length;
    uint8_t *read_data;
    size_t read_length;
    uint32_t timeout_ms;
} hil_i2c_transaction_t;

// Callback types for old API compatibility
typedef void (*hil_i2c_transaction_complete_callback_t)(uint8_t device_id, const uint8_t *read_data, size_t length);
typedef void (*hil_i2c_slave_rx_callback_t)(uint8_t device_id, uint8_t address, const uint8_t *data, size_t length);
typedef void (*hil_i2c_slave_tx_request_callback_t)(uint8_t device_id, uint8_t address, uint8_t *buffer, size_t *length);

/**
 * Initialize I2C manager
 * @return ESP_OK on success
 */
esp_err_t i2c_manager_init(void);

/**
 * Configure I2C device
 * @param device_id Device identifier (0-1)
 * @param config I2C configuration
 * @return ESP_OK on success
 */
esp_err_t i2c_configure_device(uint8_t device_id, const hil_i2c_config_t *config);

/**
 * Perform I2C master transaction (write then read)
 * @param device_id Device identifier
 * @param transaction Transaction details
 * @return ESP_OK on success
 */
esp_err_t i2c_master_transaction(uint8_t device_id, const hil_i2c_transaction_t *transaction);

/**
 * Register I2C transaction complete callback
 * @param device_id Device identifier
 * @param callback Callback function
 * @return ESP_OK on success
 */
esp_err_t i2c_register_transaction_callback(uint8_t device_id, hil_i2c_transaction_complete_callback_t callback);

/**
 * Configure I2C slave with callbacks
 * @param device_id Device identifier
 * @param config I2C configuration
 * @param rx_callback Callback for received data
 * @param tx_callback Callback for transmit requests
 * @return ESP_OK on success
 */
esp_err_t i2c_configure_slave(uint8_t device_id, const hil_i2c_config_t *config, 
                              hil_i2c_slave_rx_callback_t rx_callback,
                              hil_i2c_slave_tx_request_callback_t tx_callback);

/**
 * Get I2C statistics
 * @param device_id Device identifier
 * @param bytes_tx Pointer to store transmitted bytes count
 * @param bytes_rx Pointer to store received bytes count
 * @param errors Pointer to store error count
 * @return ESP_OK on success
 */
esp_err_t i2c_get_stats(uint8_t device_id, uint32_t *bytes_tx, uint32_t *bytes_rx, uint32_t *errors);

/**
 * Scan I2C bus for devices
 * @param device_id Device identifier
 * @param addresses Array to store found addresses
 * @param max_addresses Maximum number of addresses to store
 * @param found_count Pointer to store number of found devices
 * @return ESP_OK on success
 */
esp_err_t i2c_scan_bus(uint8_t device_id, uint8_t *addresses, size_t max_addresses, size_t *found_count);

/**
 * Close I2C device
 * @param device_id Device identifier
 * @return ESP_OK on success
 */
esp_err_t i2c_close_device(uint8_t device_id);

/**
 * Set slave TX buffer (for slave mode)
 * @param device_id Device identifier
 * @param data Data to send when master reads
 * @param length Length of data
 * @return ESP_OK on success
 */
esp_err_t i2c_slave_set_tx_buffer(uint8_t device_id, const uint8_t *data, size_t length);

#endif // I2C_MANAGER_H