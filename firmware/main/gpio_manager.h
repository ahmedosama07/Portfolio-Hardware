#ifndef GPIO_MANAGER_H
#define GPIO_MANAGER_H

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

/**
 * Initialize GPIO manager
 * @return ESP_OK on success
 */
esp_err_t gpio_manager_init(void);

/**
 * Set GPIO output state
 * @param pin GPIO pin number
 * @param state true for HIGH, false for LOW
 * @return ESP_OK on success
 */
esp_err_t gpio_set_output(uint8_t pin, bool state);

/**
 * Read GPIO input state
 * @param pin GPIO pin number
 * @param state Pointer to store state
 * @return ESP_OK on success
 */
esp_err_t gpio_read_input(uint8_t pin, bool *state);

#endif // GPIO_MANAGER_H
