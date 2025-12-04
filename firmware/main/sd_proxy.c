#include "sd_proxy.h"
#include "spi_manager.h"
#include "comm_manager.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "SD_PROXY";

static bool sd_proxy_running = false;
static uint8_t sd_spi_host = HIL_SPI_HOST_VSPI;
static uint32_t sd_clock_speed = 1000000;
static uint8_t sd_cs_pin = 15;
static uint32_t command_count = 0;
static uint32_t bytes_rx_count = 0;
//static uint32_t bytes_tx_count = 0;

static void sd_spi_slave_rx_callback(uint8_t device_id, const uint8_t *data, size_t length);

esp_err_t sd_proxy_init(void)
{
    // Configure SPI as slave for SD card emulation
    hil_spi_config_t spi_config = {
        .host = sd_spi_host,
        .clock_speed_hz = sd_clock_speed,
        .mode = HIL_SPI_MODE_0,
        .mosi_pin = 23,
        .miso_pin = 19,
        .sclk_pin = 18,
        .cs_pin = sd_cs_pin,
        .cs_active_low = true,
        .data_bits = 8,
        .quad_mode = false
    };
    
    esp_err_t ret = spi_configure_slave(0, &spi_config, sd_spi_slave_rx_callback);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure SD SPI slave: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "SD proxy initialized as SPI slave, CS=%d", sd_cs_pin);
    return ESP_OK;
}

esp_err_t sd_proxy_start(void)
{
    sd_proxy_running = true;
    ESP_LOGI(TAG, "SD proxy started");
    return ESP_OK;
}

esp_err_t sd_proxy_stop(void)
{
    sd_proxy_running = false;
    ESP_LOGI(TAG, "SD proxy stopped");
    return ESP_OK;
}

bool sd_proxy_is_running(void)
{
    return sd_proxy_running;
}

esp_err_t sd_proxy_configure_spi(uint8_t spi_host, uint32_t clock_speed, uint8_t cs_pin)
{
    if (spi_host > HIL_SPI_HOST_HSPI || cs_pin > 39) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Close existing SPI if running
    if (sd_proxy_running) {
        sd_proxy_stop();
    }
    
    spi_close_device(0);
    
    sd_spi_host = spi_host;
    sd_clock_speed = clock_speed;
    sd_cs_pin = cs_pin;
    
    // Reconfigure SPI
    hil_spi_config_t spi_config = {
        .host = sd_spi_host,
        .clock_speed_hz = sd_clock_speed,
        .mode = HIL_SPI_MODE_0,
        .mosi_pin = (spi_host == HIL_SPI_HOST_VSPI) ? 23 : 13,
        .miso_pin = (spi_host == HIL_SPI_HOST_VSPI) ? 19 : 12,
        .sclk_pin = (spi_host == HIL_SPI_HOST_VSPI) ? 18 : 14,
        .cs_pin = sd_cs_pin,
        .cs_active_low = true,
        .data_bits = 8,
        .quad_mode = false
    };
    
    esp_err_t ret = spi_configure_slave(0, &spi_config, sd_spi_slave_rx_callback);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "SD proxy reconfigured: host=%d, speed=%lu, CS=%d", 
                 spi_host, clock_speed, cs_pin);
    }
    
    return ret;
}

esp_err_t sd_proxy_get_stats(uint32_t *commands, uint32_t *bytes_rx, uint32_t *bytes_tx)
{
    uint32_t spi_rx, spi_tx, spi_errors;
    spi_get_stats(0, &spi_tx, &spi_rx, &spi_errors);
    
    if (commands) *commands = command_count;
    if (bytes_rx) *bytes_rx = spi_rx;
    if (bytes_tx) *bytes_tx = spi_tx;
    
    return ESP_OK;
}

static void sd_spi_slave_rx_callback(uint8_t device_id, const uint8_t *data, size_t length)
{
    if (!sd_proxy_running || length == 0) {
        return;
    }
    
    command_count++;
    bytes_rx_count += length;
    
    // SD cards use specific command structure
    // First byte after CS low is command byte
    uint8_t command_byte = data[0];
    
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "sd_spi_command");
    cJSON_AddNumberToObject(root, "device_id", device_id);
    cJSON_AddNumberToObject(root, "command", command_byte);
    cJSON_AddNumberToObject(root, "length", length);
    
    // Parse common SD commands
    const char *cmd_name = "UNKNOWN";
    switch (command_byte) {
        case 0x40: cmd_name = "CMD0"; break;
        case 0x41: cmd_name = "CMD1"; break;
        case 0x48: cmd_name = "CMD8"; break;
        case 0x49: cmd_name = "CMD9"; break;
        case 0x4A: cmd_name = "CMD10"; break;
        case 0x50: cmd_name = "CMD16"; break;
        case 0x51: cmd_name = "CMD17"; break;
        case 0x52: cmd_name = "CMD18"; break;
        case 0x58: cmd_name = "CMD24"; break;
        case 0x59: cmd_name = "CMD25"; break;
        case 0x7A: cmd_name = "CMD58"; break;
    }
    cJSON_AddStringToObject(root, "cmd_name", cmd_name);
    
    cJSON *data_array = cJSON_CreateArray();
    for (size_t i = 0; i < length && i < 8; i++) {
        cJSON_AddItemToArray(data_array, cJSON_CreateNumber(data[i]));
    }
    cJSON_AddItemToObject(root, "data", data_array);
    
    char *json_str = cJSON_PrintUnformatted(root);
    comm_send_json(json_str, 0);
    
    free(json_str);
    cJSON_Delete(root);
}