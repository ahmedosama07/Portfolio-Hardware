#ifndef TWAI_MANAGER_H
#define TWAI_MANAGER_H

#include "esp_err.h"
#include "common_types.h"

/**
 * Initialize TWAI/CAN manager
 * Sets up TWAI driver with default 500kbps configuration
 * @return ESP_OK on success
 */
esp_err_t twai_manager_init(void);

/**
 * Send a CAN frame
 * @param frame Pointer to frame structure
 * @return ESP_OK on success
 */
esp_err_t twai_manager_send_frame(const twai_frame_ext_t *frame);

/**
 * Configure TWAI bitrate and modes
 * @param bitrate Bitrate in bps (125000, 250000, 500000, 1000000)
 * @param enable_rx Enable reception
 * @param enable_tx Enable transmission
 * @return ESP_OK on success
 */
esp_err_t twai_manager_configure(uint32_t bitrate, bool enable_rx, bool enable_tx);

#endif // TWAI_MANAGER_H
