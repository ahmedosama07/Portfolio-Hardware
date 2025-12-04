#ifndef SCENARIO_ENGINE_H
#define SCENARIO_ENGINE_H

#include "esp_err.h"

/**
 * Initialize scenario engine
 * Creates scenario execution task
 */
void scenario_engine_init(void);

/**
 * Load scenario from JSON string
 * @param json_str JSON scenario definition
 * @return ESP_OK on success
 */
esp_err_t scenario_engine_load_json(const char *json_str);

/**
 * Start scenario execution
 */
void scenario_engine_start(void);

/**
 * Stop scenario execution
 */
void scenario_engine_stop(void);

/**
 * Pause scenario execution
 */
void scenario_engine_pause(void);

/**
 * Resume scenario execution
 */
void scenario_engine_resume(void);

#endif // SCENARIO_ENGINE_H
