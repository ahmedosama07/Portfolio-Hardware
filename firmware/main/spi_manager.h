#ifndef SPI_MANAGER_H
#define SPI_MANAGER_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "driver/spi_master.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_SPI_DEVICES 4
#define SPI_BUFFER_SIZE 256

typedef enum {
    HIL_SPI_MODE_0 = 0, // CPOL=0, CPHA=0
    HIL_SPI_MODE_1,     // CPOL=0, CPHA=1
    HIL_SPI_MODE_2,     // CPOL=1, CPHA=0
    HIL_SPI_MODE_3      // CPOL=1, CPHA=1
} hil_spi_mode_t;

typedef enum {
    HIL_SPI_HOST_VSPI = SPI2_HOST,
    HIL_SPI_HOST_HSPI = SPI3_HOST
} hil_spi_host_t; 

typedef struct {
    hil_spi_host_t host;
    uint32_t clock_speed_hz;
    hil_spi_mode_t mode;
    uint8_t mosi_pin;
    uint8_t miso_pin;
    uint8_t sclk_pin;
    uint8_t cs_pin;
    bool cs_active_low;
    uint8_t data_bits;
    bool quad_mode;
} hil_spi_config_t;

typedef struct {
    uint8_t device_id;
    uint8_t *tx_data;
    uint8_t *rx_data;
    size_t length;
    uint32_t timeout_ms;
    bool cs_control; // Whether to control CS line
} hil_spi_transaction_t;

typedef void (*hil_spi_transaction_complete_callback_t)(uint8_t device_id, const uint8_t *rx_data, size_t length);
typedef void (*hil_spi_slave_rx_callback_t)(uint8_t device_id, const uint8_t *data, size_t length);

/**
 * Initialize SPI manager
 * @return ESP_OK on success
 */
esp_err_t spi_manager_init(void);

/**
 * Configure SPI device
 * @param device_id Device identifier (0-3)
 * @param config SPI configuration
 * @return ESP_OK on success
 */
esp_err_t spi_configure_device(uint8_t device_id, const hil_spi_config_t *config);

/**
 * Perform SPI transaction
 * @param device_id Device identifier
 * @param transaction Transaction details
 * @return ESP_OK on success
 */
esp_err_t spi_perform_transaction(uint8_t device_id, const hil_spi_transaction_t *transaction);

/**
 * Register transaction complete callback
 * @param device_id Device identifier
 * @param callback Callback function
 * @return ESP_OK on success
 */
esp_err_t spi_register_transaction_callback(uint8_t device_id, hil_spi_transaction_complete_callback_t callback);

/**
 * Configure as SPI slave device
 * @param device_id Device identifier
 * @param config SPI configuration
 * @param rx_callback Callback for received data
 * @return ESP_OK on success
 */
esp_err_t spi_configure_slave(uint8_t device_id, const hil_spi_config_t *config, hil_spi_slave_rx_callback_t rx_callback);

/**
 * Send data as SPI slave
 * @param device_id Device identifier
 * @param data Data to send
 * @param length Data length
 * @return ESP_OK on success
 */
esp_err_t spi_slave_send(uint8_t device_id, const uint8_t *data, size_t length);

/**
 * Get SPI statistics
 * @param device_id Device identifier
 * @param bytes_tx Pointer to store transmitted bytes count
 * @param bytes_rx Pointer to store received bytes count
 * @param errors Pointer to store error count
 * @return ESP_OK on success
 */
esp_err_t spi_get_stats(uint8_t device_id, uint32_t *bytes_tx, uint32_t *bytes_rx, uint32_t *errors);

/**
 * Close SPI device
 * @param device_id Device identifier
 * @return ESP_OK on success
 */
esp_err_t spi_close_device(uint8_t device_id);

#endif // SPI_MANAGER_H