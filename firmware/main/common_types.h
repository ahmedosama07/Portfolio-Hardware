#ifndef COMMON_TYPES_H
#define COMMON_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define MAX_DEVICE_ID_LEN 32
#define MAX_ACTION_LEN 32
#define MAX_PAYLOAD_SIZE 256

// Scenario event structure
typedef struct {
    uint32_t time_ms;
    char device_id[MAX_DEVICE_ID_LEN];
    char action[MAX_ACTION_LEN];
    uint8_t payload[MAX_PAYLOAD_SIZE];
    uint16_t payload_len;
} scenario_event_t;

// Log entry structure
typedef struct {
    uint32_t timestamp_ms;
    char device_id[MAX_DEVICE_ID_LEN];
    uint8_t log_type;  // 0=info, 1=warning, 2=error, 3=data
    uint8_t data[128];
    uint16_t data_len;
} log_entry_t;

// TWAI frame (CAN)
typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    bool extended;
    bool rtr;
} twai_frame_ext_t;

// GPS configuration
typedef struct {
    uint8_t uart_num;
    uint32_t baud_rate;
    uint16_t update_rate_ms;
    bool enabled;
} gps_config_t;

// GPS path point
typedef struct {
    double latitude;
    double longitude;
    float speed_m_s;
    uint32_t duration_ms;
} gps_waypoint_t;

// IMU configuration
typedef struct {
    uint8_t i2c_addr;
    uint8_t i2c_port;
    bool use_spi;
    uint8_t spi_cs_pin;
    float accel_scale;
    float gyro_scale;
} imu_config_t;

// IMU data
typedef struct {
    float accel_x;
    float accel_y;
    float accel_z;
    float gyro_x;
    float gyro_y;
    float gyro_z;
    float temp;
} imu_data_t;

// System state
typedef enum {
    SYS_STATE_IDLE,
    SYS_STATE_READY,
    SYS_STATE_RUNNING,
    SYS_STATE_PAUSED,
    SYS_STATE_ERROR
} system_state_t;

// Global queues (extern declarations)
extern QueueHandle_t q_scenario_events;
extern QueueHandle_t q_twai_tx;
extern QueueHandle_t q_log;

#endif // COMMON_TYPES_H