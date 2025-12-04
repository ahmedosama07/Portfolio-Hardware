#ifndef COMM_MANAGER_H
#define COMM_MANAGER_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"

/**
 * Initialize communication manager
 * Sets up USB-UART interface for PC communication
 */
void comm_manager_init(void);

/**
 * Send JSON response to PC
 * @param json JSON string to send
 * @param ticks_to_wait Timeout in FreeRTOS ticks
 * @return ESP_OK on success
 */
esp_err_t comm_send_json(const char *json, TickType_t ticks_to_wait);

/**
 * Send binary data to PC
 * @param data Data buffer
 * @param len Length of data
 * @return ESP_OK on success
 */
esp_err_t comm_send_binary(const uint8_t *data, size_t len);

#endif // COMM_MANAGER_H