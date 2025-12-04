#ifndef GPS_PROXY_H
#define GPS_PROXY_H

#include "esp_err.h"
#include <stdbool.h>

/**
 * Initialize GPS proxy
 * Simple UART bridge for NMEA data
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_init(void);

/**
 * Start GPS proxy
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_start(void);

/**
 * Stop GPS proxy
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_stop(void);

/**
 * Check if GPS proxy is running
 * @return true if running
 */
bool gps_proxy_is_running(void);

/**
 * Set GPS UART configuration
 * @param uart_num UART number (1-2)
 * @param baud_rate Baud rate
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_set_uart(uint8_t uart_num, uint32_t baud_rate);

/**
 * Get GPS proxy statistics
 * @param nmea_sent Pointer to store NMEA sentences sent count
 * @param bytes_rx Pointer to store bytes received count
 * @param bytes_tx Pointer to store bytes transmitted count
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_get_stats(uint32_t *nmea_sent, uint32_t *bytes_rx, uint32_t *bytes_tx);

/**
 * Send NMEA sentence over GPS UART
 * @param nmea_sentence NMEA sentence string
 * @return ESP_OK on success
 */
esp_err_t gps_proxy_send_nmea(const char *nmea_sentence);

#endif // GPS_PROXY_H