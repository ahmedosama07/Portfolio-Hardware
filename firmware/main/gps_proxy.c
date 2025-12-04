#include "gps_proxy.h"
#include "uart_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "GPS_PROXY";

static bool gps_proxy_running = false;
static uint8_t gps_uart_num = 2;
static uint32_t gps_baud_rate = 9600;
static uint32_t nmea_sent_count = 0;
static uint32_t bytes_rx_count = 0;
static uint32_t bytes_tx_count = 0;

static void gps_uart_rx_callback(uint8_t uart_num, const uint8_t *data, size_t length);

esp_err_t gps_proxy_init(void)
{
    // Default GPS configuration (UART2 @ 9600)
    hil_uart_config_t uart_config = {
        .uart_num = gps_uart_num,
        .baud_rate = gps_baud_rate,
        .data_bits = UART_DATA_8_BITS,
        .stop_bits = UART_STOP_BITS_1,
        .parity = UART_PARITY_DISABLE,
        .tx_enabled = true,
        .rx_enabled = true,
        .tx_pin = 17,
        .rx_pin = 16
    };
    
    esp_err_t ret = uart_configure(&uart_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPS UART: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Register RX callback
    ret = uart_register_rx_callback(gps_uart_num, gps_uart_rx_callback);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to register GPS RX callback");
    }
    
    ESP_LOGI(TAG, "GPS proxy initialized on UART%d @ %lu bps", gps_uart_num, gps_baud_rate);
    return ESP_OK;
}

esp_err_t gps_proxy_start(void)
{
    gps_proxy_running = true;
    ESP_LOGI(TAG, "GPS proxy started");
    return ESP_OK;
}

esp_err_t gps_proxy_stop(void)
{
    gps_proxy_running = false;
    ESP_LOGI(TAG, "GPS proxy stopped");
    return ESP_OK;
}

bool gps_proxy_is_running(void)
{
    return gps_proxy_running;
}

esp_err_t gps_proxy_set_uart(uint8_t uart_num, uint32_t baud_rate)
{
    if (uart_num < 1 || uart_num > 2) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Close existing UART if running
    if (gps_proxy_running) {
        gps_proxy_stop();
    }
    
    uart_close(gps_uart_num);
    
    gps_uart_num = uart_num;
    gps_baud_rate = baud_rate;
    
    // Reconfigure UART
    hil_uart_config_t uart_config = {
        .uart_num = gps_uart_num,
        .baud_rate = gps_baud_rate,
        .data_bits = UART_DATA_8_BITS,
        .stop_bits = UART_STOP_BITS_1,
        .parity = UART_PARITY_DISABLE,
        .tx_enabled = true,
        .rx_enabled = true,
        .tx_pin = (uart_num == 1) ? 4 : 17,
        .rx_pin = (uart_num == 1) ? 5 : 16
    };
    
    esp_err_t ret = uart_configure(&uart_config);
    if (ret == ESP_OK) {
        uart_register_rx_callback(gps_uart_num, gps_uart_rx_callback);
        ESP_LOGI(TAG, "GPS proxy moved to UART%d @ %lu bps", uart_num, baud_rate);
    }
    
    return ret;
}

esp_err_t gps_proxy_get_stats(uint32_t *nmea_sent, uint32_t *bytes_rx, uint32_t *bytes_tx)
{
    uint32_t uart_rx, uart_tx, uart_errors;
    uart_get_stats(gps_uart_num, &uart_rx, &uart_tx, &uart_errors);
    
    if (nmea_sent) *nmea_sent = nmea_sent_count;
    if (bytes_rx) *bytes_rx = uart_rx;
    if (bytes_tx) *bytes_tx = uart_tx;
    
    return ESP_OK;
}

static void gps_uart_rx_callback(uint8_t uart_num, const uint8_t *data, size_t length)
{
    if (!gps_proxy_running || uart_num != gps_uart_num) {
        return;
    }
    
    bytes_rx_count += length;
    
    // Forward raw UART data to PC for GUI to parse
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "gps_raw_data");
    cJSON_AddNumberToObject(root, "uart_num", uart_num);
    cJSON_AddNumberToObject(root, "length", length);
    
    // Convert data to hex string for transmission
    char hex_buffer[512] = {0};
    for (size_t i = 0; i < length && i < 256; i++) {
        char hex[3];
        snprintf(hex, sizeof(hex), "%02X", data[i]);
        strncat(hex_buffer, hex, sizeof(hex_buffer) - strlen(hex_buffer) - 1);
    }
    
    cJSON_AddStringToObject(root, "hex_data", hex_buffer);
    
    char *json_str = cJSON_PrintUnformatted(root);
    comm_send_json(json_str, 0);
    
    free(json_str);
    cJSON_Delete(root);
}

// Simple function to send NMEA sentence (called from GUI via command)
esp_err_t gps_proxy_send_nmea(const char *nmea_sentence)
{
    if (!gps_proxy_running || nmea_sentence == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    size_t length = strlen(nmea_sentence);
    esp_err_t ret = uart_send(gps_uart_num, (const uint8_t*)nmea_sentence, length, 1000);
    
    if (ret == ESP_OK) {
        nmea_sent_count++;
        bytes_tx_count += length;
        ESP_LOGD(TAG, "Sent NMEA: %.*s", (int)length, nmea_sentence);
    }
    
    return ret;
}