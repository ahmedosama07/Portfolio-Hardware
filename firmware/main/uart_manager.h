#ifndef UART_MANAGER_H
#define UART_MANAGER_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "driver/uart.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_UART_INSTANCES 3
#define UART_RX_BUFFER_SIZE 1024
#define UART_TX_BUFFER_SIZE 1024

typedef struct {
    uint8_t uart_num;
    uint32_t baud_rate;
    uart_word_length_t data_bits;
    uart_stop_bits_t stop_bits;
    uart_parity_t parity;
    bool tx_enabled;
    bool rx_enabled;
    uint8_t tx_pin;
    uint8_t rx_pin;
} hil_uart_config_t;

typedef struct {
    uint8_t uart_num;
    uint8_t *data;
    size_t length;
    uint32_t timestamp_ms;
} hil_uart_rx_packet_t;

typedef struct {
    uint8_t uart_num;
    uint8_t *data;
    size_t length;
} hil_uart_tx_packet_t;

typedef void (*hil_uart_rx_callback_t)(uint8_t uart_num, const uint8_t *data, size_t length);
typedef void (*hil_uart_tx_complete_callback_t)(uint8_t uart_num);

/**
 * Initialize UART manager
 * @return ESP_OK on success
 */
esp_err_t uart_manager_init(void);

/**
 * Configure a UART instance
 * @param config UART configuration
 * @return ESP_OK on success
 */
esp_err_t uart_configure(const hil_uart_config_t *config);

/**
 * Send data over UART
 * @param uart_num UART instance number
 * @param data Data to send
 * @param length Data length
 * @param timeout_ms Timeout in milliseconds
 * @return ESP_OK on success
 */
esp_err_t uart_send(uint8_t uart_num, const uint8_t *data, size_t length, uint32_t timeout_ms);

/**
 * Register RX callback for a UART instance
 * @param uart_num UART instance number
 * @param callback Callback function
 * @return ESP_OK on success
 */
esp_err_t uart_register_rx_callback(uint8_t uart_num, hil_uart_rx_callback_t callback);

/**
 * Register TX complete callback
 * @param uart_num UART instance number
 * @param callback Callback function
 * @return ESP_OK on success
 */
esp_err_t uart_register_tx_complete_callback(uint8_t uart_num, hil_uart_tx_complete_callback_t callback);

/**
 * Get UART statistics
 * @param uart_num UART instance number
 * @param bytes_rx Pointer to store received bytes count
 * @param bytes_tx Pointer to store transmitted bytes count
 * @param errors Pointer to store error count
 * @return ESP_OK on success
 */
esp_err_t uart_get_stats(uint8_t uart_num, uint32_t *bytes_rx, uint32_t *bytes_tx, uint32_t *errors);

/**
 * Enable/disable flow control
 * @param uart_num UART instance number
 * @param enable Enable or disable flow control
 * @param rts_pin RTS pin number
 * @param cts_pin CTS pin number
 * @return ESP_OK on success
 */
esp_err_t uart_set_flow_control(uint8_t uart_num, bool enable, int8_t rts_pin, int8_t cts_pin);

/**
 * Close UART instance
 * @param uart_num UART instance number
 * @return ESP_OK on success
 */
esp_err_t uart_close(uint8_t uart_num);

#endif // UART_MANAGER_H