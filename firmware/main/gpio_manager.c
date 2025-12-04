#include "gpio_manager.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "GPIO_MGR";

esp_err_t gpio_manager_init(void)
{
    ESP_LOGI(TAG, "GPIO manager initialized");
    return ESP_OK;
}

esp_err_t gpio_set_output(uint8_t pin, bool state)
{
    if (pin > 39) return ESP_ERR_INVALID_ARG;  // ESP32 has GPIO 0-39
    
    // Configure as output
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << pin),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPIO%d: %s", pin, esp_err_to_name(ret));
        return ret;
    }
    
    // Set the level
    gpio_set_level(pin, state ? 1 : 0);
    
    ESP_LOGD(TAG, "GPIO%d = %d", pin, state);
    return ESP_OK;
}

esp_err_t gpio_read_input(uint8_t pin, bool *state)
{
    if (!state || pin > 39) return ESP_ERR_INVALID_ARG;
    
    // Configure as input
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << pin),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,  // Enable pull-up for input
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPIO%d as input: %s", pin, esp_err_to_name(ret));
        return ret;
    }
    
    *state = gpio_get_level(pin);
    ESP_LOGI(TAG, "GPIO%d read as %s", pin, *state ? "HIGH" : "LOW");
    return ESP_OK;
}