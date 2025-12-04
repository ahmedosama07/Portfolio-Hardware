#ifndef SD_PROXY_H
#define SD_PROXY_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * Initialize SD proxy
 * Simple SPI bridge for SD card emulation
 * @return ESP_OK on success
 */
esp_err_t sd_proxy_init(void);

/**
 * Start SD proxy
 * @return ESP_OK on success
 */
esp_err_t sd_proxy_start(void);

/**
 * Stop SD proxy
 * @return ESP_OK on success
 */
esp_err_t sd_proxy_stop(void);

/**
 * Check if SD proxy is running
 * @return true if running
 */
bool sd_proxy_is_running(void);

/**
 * Configure SD SPI settings
 * @param spi_host SPI host (VSPI or HSPI)
 * @param clock_speed Clock speed in Hz
 * @param cs_pin CS pin number
 * @return ESP_OK on success
 */
esp_err_t sd_proxy_configure_spi(uint8_t spi_host, uint32_t clock_speed, uint8_t cs_pin);

/**
 * Get SD proxy statistics
 * @param commands Pointer to store command count
 * @param bytes_rx Pointer to store bytes received count
 * @param bytes_tx Pointer to store bytes transmitted count
 * @return ESP_OK on success
 */
esp_err_t sd_proxy_get_stats(uint32_t *commands, uint32_t *bytes_rx, uint32_t *bytes_tx);

#endif // SD_PROXY_H