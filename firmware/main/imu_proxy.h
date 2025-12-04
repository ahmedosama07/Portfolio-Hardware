#ifndef IMU_PROXY_H
#define IMU_PROXY_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * Initialize IMU proxy
 * Simple I2C bridge for sensor data
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_init(void);

/**
 * Start IMU proxy
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_start(void);

/**
 * Stop IMU proxy
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_stop(void);

/**
 * Check if IMU proxy is running
 * @return true if running
 */
bool imu_proxy_is_running(void);

/**
 * Configure IMU I2C settings
 * @param i2c_port I2C port (0-1)
 * @param address I2C address
 * @param clock_speed Clock speed in Hz
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_configure_i2c(uint8_t i2c_port, uint8_t address, uint32_t clock_speed);

/**
 * Get IMU proxy statistics
 * @param transactions Pointer to store transaction count
 * @param bytes_rx Pointer to store bytes received count
 * @param bytes_tx Pointer to store bytes transmitted count
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_get_stats(uint32_t *transactions, uint32_t *bytes_rx, uint32_t *bytes_tx);

/**
 * Set IMU data to be sent when master reads
 * @param data Data buffer
 * @param length Length of data
 * @return ESP_OK on success
 */
esp_err_t imu_proxy_set_data(const uint8_t *data, size_t length);

#endif // IMU_PROXY_H