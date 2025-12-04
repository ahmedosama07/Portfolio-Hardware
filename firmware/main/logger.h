#ifndef LOGGER_H
#define LOGGER_H

#include "esp_err.h"
#include "common_types.h"

/**
 * Initialize logger
 * Creates logging task
 */
void logger_init(void);

/**
 * Enqueue log entry
 * @param entry Log entry to queue
 * @return ESP_OK on success
 */
esp_err_t log_enqueue(const log_entry_t *entry);

#endif // LOGGER_H