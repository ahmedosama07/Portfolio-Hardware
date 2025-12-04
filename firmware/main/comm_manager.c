#include "comm_manager.h"
#include "common_types.h"
#include "twai_manager.h"
#include "uart_manager.h"
#include "i2c_manager.h"
#include "spi_manager.h"
#include "gpio_manager.h"
#include "gps_proxy.h"
#include "imu_proxy.h"
#include "sd_proxy.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "cJSON.h"

static const char *TAG = "COMM_MGR";

#define UART_NUM UART_NUM_0
#define UART_BUF_SIZE 2048
#define UART_TX_PIN 1
#define UART_RX_PIN 3

static uint8_t rx_buffer[UART_BUF_SIZE];
static char json_buffer[2048];

static void process_command(const char *json_str);
static void comm_task(void *pvParameters);

void comm_manager_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(UART_NUM, UART_BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM, UART_TX_PIN, UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    // Create communication task
    xTaskCreate(comm_task, "comm_task", 4096, NULL, 10, NULL);

    ESP_LOGI(TAG, "Communication manager started on UART%d @ 115200", UART_NUM);
}

esp_err_t comm_send_json(const char *json, TickType_t ticks_to_wait)
{
    if (!json)
        return ESP_ERR_INVALID_ARG;

    // Frame: <STX>json<ETX>
    uart_write_bytes(UART_NUM, "\x02", 1);
    int len = uart_write_bytes(UART_NUM, json, strlen(json));
    uart_write_bytes(UART_NUM, "\x03\n", 2);

    return (len > 0) ? ESP_OK : ESP_FAIL;
}

esp_err_t comm_send_binary(const uint8_t *data, size_t len)
{
    if (!data || len == 0)
        return ESP_ERR_INVALID_ARG;

    int written = uart_write_bytes(UART_NUM, (const char *)data, len);
    return (written == len) ? ESP_OK : ESP_FAIL;
}

static void comm_task(void *pvParameters)
{
    int pos = 0;
    bool in_message = false;

    while (1)
    {
        int len = uart_read_bytes(UART_NUM, rx_buffer, UART_BUF_SIZE, pdMS_TO_TICKS(100));

        for (int i = 0; i < len; i++)
        {
            if (rx_buffer[i] == 0x02)
            {
                // Start of message
                in_message = true;
                pos = 0;
            }
            else if (rx_buffer[i] == 0x03 && in_message)
            {
                // End of message
                json_buffer[pos] = '\0';
                process_command(json_buffer);
                in_message = false;
                pos = 0;
            }
            else if (in_message && pos < sizeof(json_buffer) - 1)
            {
                json_buffer[pos++] = rx_buffer[i];
            }
        }
    }
}

static void process_command(const char *json_str)
{
    cJSON *root = cJSON_Parse(json_str);
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to parse JSON");
        comm_send_json("{\"error\":\"Invalid JSON\"}", portMAX_DELAY);
        return;
    }

    cJSON *cmd = cJSON_GetObjectItem(root, "cmd");
    if (!cmd || !cJSON_IsString(cmd))
    {
        cJSON_Delete(root);
        comm_send_json("{\"error\":\"Missing cmd field\"}", portMAX_DELAY);
        return;
    }

    const char *command = cmd->valuestring;
    ESP_LOGI(TAG, "Received command: %s", command);

    if (strcmp(command, "get_status") == 0)
    {
        cJSON *response = cJSON_CreateObject();
        cJSON_AddStringToObject(response, "status", "ok");
        cJSON_AddStringToObject(response, "version", "1.0.0");
        cJSON_AddNumberToObject(response, "free_heap", esp_get_free_heap_size());

        char *resp_str = cJSON_PrintUnformatted(response);
        comm_send_json(resp_str, portMAX_DELAY);
        free(resp_str);
        cJSON_Delete(response);
    }
    else if (strcmp(command, "uart_configure") == 0)
    {
        cJSON *uart_num_obj = cJSON_GetObjectItem(root, "uart_num");
        cJSON *baud_obj = cJSON_GetObjectItem(root, "baud_rate");
        cJSON *data_bits_obj = cJSON_GetObjectItem(root, "data_bits");
        cJSON *stop_bits_obj = cJSON_GetObjectItem(root, "stop_bits");
        cJSON *parity_obj = cJSON_GetObjectItem(root, "parity");
        cJSON *tx_pin_obj = cJSON_GetObjectItem(root, "tx_pin");
        cJSON *rx_pin_obj = cJSON_GetObjectItem(root, "rx_pin");

        if (uart_num_obj && baud_obj)
        {
            hil_uart_config_t uart_config = {0};
            uart_config.uart_num = uart_num_obj->valueint;
            uart_config.baud_rate = baud_obj->valueint;

            // Set data bits
            if (data_bits_obj)
            {
                switch (data_bits_obj->valueint)
                {
                case 5:
                    uart_config.data_bits = UART_DATA_5_BITS;
                    break;
                case 6:
                    uart_config.data_bits = UART_DATA_6_BITS;
                    break;
                case 7:
                    uart_config.data_bits = UART_DATA_7_BITS;
                    break;
                case 8:
                    uart_config.data_bits = UART_DATA_8_BITS;
                    break;
                default:
                    uart_config.data_bits = UART_DATA_8_BITS;
                    break;
                }
            }
            else
            {
                uart_config.data_bits = UART_DATA_8_BITS;
            }

            // Set stop bits
            if (stop_bits_obj)
            {
                switch (stop_bits_obj->valueint)
                {
                case 1:
                    uart_config.stop_bits = UART_STOP_BITS_1;
                    break;
                case 2:
                    uart_config.stop_bits = UART_STOP_BITS_2;
                    break;
                case 3:
                    uart_config.stop_bits = UART_STOP_BITS_1_5;
                    break;
                default:
                    uart_config.stop_bits = UART_STOP_BITS_1;
                    break;
                }
            }
            else
            {
                uart_config.stop_bits = UART_STOP_BITS_1;
            }

            // Set parity
            if (parity_obj)
            {
                const char *parity_str = parity_obj->valuestring;
                if (strcmp(parity_str, "even") == 0)
                {
                    uart_config.parity = UART_PARITY_EVEN;
                }
                else if (strcmp(parity_str, "odd") == 0)
                {
                    uart_config.parity = UART_PARITY_ODD;
                }
                else
                {
                    uart_config.parity = UART_PARITY_DISABLE;
                }
            }
            else
            {
                uart_config.parity = UART_PARITY_DISABLE;
            }

            uart_config.tx_enabled = true;
            uart_config.rx_enabled = true;
            uart_config.tx_pin = tx_pin_obj ? tx_pin_obj->valueint : 1;
            uart_config.rx_pin = rx_pin_obj ? rx_pin_obj->valueint : 3;

            esp_err_t err = uart_configure(&uart_config);
            if (err == ESP_OK)
            {
                comm_send_json("{\"status\":\"uart_configured\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to configure UART\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "uart_write") == 0)
    {
        cJSON *uart_num_obj = cJSON_GetObjectItem(root, "uart_num");
        cJSON *data_obj = cJSON_GetObjectItem(root, "data");

        if (uart_num_obj && data_obj && cJSON_IsArray(data_obj))
        {
            uint8_t uart_num = uart_num_obj->valueint;
            int array_size = cJSON_GetArraySize(data_obj);
            uint8_t *data = malloc(array_size);

            for (int i = 0; i < array_size; i++)
            {
                cJSON *byte = cJSON_GetArrayItem(data_obj, i);
                data[i] = byte->valueint;
            }

            esp_err_t err = uart_send(uart_num, data, array_size, 1000);
            free(data);

            if (err == ESP_OK)
            {
                comm_send_json("{\"status\":\"uart_data_sent\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to send UART data\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "i2c_transaction") == 0)
    {
        cJSON *device_id_obj = cJSON_GetObjectItem(root, "device_id");
        cJSON *address_obj = cJSON_GetObjectItem(root, "address");
        cJSON *write_data_obj = cJSON_GetObjectItem(root, "write_data");
        cJSON *read_length_obj = cJSON_GetObjectItem(root, "read_length");

        if (device_id_obj && address_obj)
        {
            hil_i2c_transaction_t transaction = {0};
            transaction.device_id = device_id_obj->valueint;
            transaction.address = address_obj->valueint;
            transaction.timeout_ms = 100;

            if (write_data_obj && cJSON_IsArray(write_data_obj))
            {
                int write_size = cJSON_GetArraySize(write_data_obj);
                transaction.write_data = malloc(write_size);
                transaction.write_length = write_size;

                for (int i = 0; i < write_size; i++)
                {
                    cJSON *byte = cJSON_GetArrayItem(write_data_obj, i);
                    transaction.write_data[i] = byte->valueint;
                }
            }

            if (read_length_obj)
            {
                transaction.read_length = read_length_obj->valueint;
                transaction.read_data = malloc(transaction.read_length);
            }

            esp_err_t err = i2c_master_transaction(transaction.device_id, &transaction);

            free(transaction.write_data);
            free(transaction.read_data);

            if (err == ESP_OK)
            {
                comm_send_json("{\"status\":\"i2c_transaction_complete\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed I2C transaction\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "spi_transaction") == 0)
    {
        cJSON *device_id_obj = cJSON_GetObjectItem(root, "device_id");
        cJSON *tx_data_obj = cJSON_GetObjectItem(root, "tx_data");
        cJSON *rx_length_obj = cJSON_GetObjectItem(root, "rx_length");

        if (device_id_obj && tx_data_obj && rx_length_obj)
        {
            hil_spi_transaction_t transaction = {0};
            transaction.device_id = device_id_obj->valueint;
            transaction.length = rx_length_obj->valueint;
            transaction.timeout_ms = 100;

            if (cJSON_IsArray(tx_data_obj))
            {
                int tx_size = cJSON_GetArraySize(tx_data_obj);
                transaction.tx_data = malloc(tx_size);
                transaction.length = tx_size; // Override if TX data provided

                for (int i = 0; i < tx_size; i++)
                {
                    cJSON *byte = cJSON_GetArrayItem(tx_data_obj, i);
                    transaction.tx_data[i] = byte->valueint;
                }
            }

            esp_err_t err = spi_perform_transaction(transaction.device_id, &transaction);
            free(transaction.tx_data);

            if (err == ESP_OK)
            {
                comm_send_json("{\"status\":\"spi_transaction_complete\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed SPI transaction\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "gps_proxy_send") == 0)
    {
        cJSON *nmea_obj = cJSON_GetObjectItem(root, "nmea");

        if (nmea_obj && cJSON_IsString(nmea_obj))
        {
            esp_err_t err = gps_proxy_send_nmea(nmea_obj->valuestring);
            if (err == ESP_OK)
            {
                comm_send_json("{\"status\":\"nmea_sent\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to send NMEA\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "twai_send") == 0)
    {
        cJSON *id_obj = cJSON_GetObjectItem(root, "id");
        cJSON *data_obj = cJSON_GetObjectItem(root, "data");

        if (id_obj && data_obj && cJSON_IsArray(data_obj))
        {
            twai_frame_ext_t frame = {0};
            frame.id = id_obj->valueint;
            frame.extended = false;
            frame.rtr = false;

            int array_size = cJSON_GetArraySize(data_obj);
            frame.dlc = (array_size > 8) ? 8 : array_size;

            for (int i = 0; i < frame.dlc; i++)
            {
                cJSON *byte = cJSON_GetArrayItem(data_obj, i);
                frame.data[i] = byte->valueint;
            }

            if (twai_manager_send_frame(&frame) == ESP_OK)
            {
                comm_send_json("{\"status\":\"sent\"}", portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to send frame\"}", portMAX_DELAY);
            }
        }
    }
    else if (strcmp(command, "gps_start") == 0)
    {
        gps_proxy_start();
        comm_send_json("{\"status\":\"started\"}", portMAX_DELAY);
    }
    else if (strcmp(command, "gps_stop") == 0)
    {
        gps_proxy_stop();
        comm_send_json("{\"status\":\"stopped\"}", portMAX_DELAY);
    }
    else if (strcmp(command, "gpio_set") == 0)
    {
        cJSON *pin_obj = cJSON_GetObjectItem(root, "pin");
        cJSON *state_obj = cJSON_GetObjectItem(root, "state");

        if (pin_obj && state_obj)
        {
            uint8_t pin = (uint8_t)pin_obj->valueint;
            bool state = state_obj->valueint ? true : false;

            esp_err_t err = gpio_set_output(pin, state);
            if (err == ESP_OK)
            {
                char response[64];
                snprintf(response, sizeof(response),
                         "{\"status\":\"gpio_set\", \"pin\":%d, \"state\":%d}",
                         pin, state);
                comm_send_json(response, portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to set GPIO\"}", portMAX_DELAY);
            }
        }
        else
        {
            comm_send_json("{\"error\":\"Missing pin or state\"}", portMAX_DELAY);
        }
    }
    else if (strcmp(command, "gpio_get") == 0)
    {
        cJSON *pin_obj = cJSON_GetObjectItem(root, "pin");

        if (pin_obj)
        {
            uint8_t pin = (uint8_t)pin_obj->valueint;
            bool state;

            esp_err_t err = gpio_read_input(pin, &state);
            if (err == ESP_OK)
            {
                char response[64];
                snprintf(response, sizeof(response),
                         "{\"status\":\"gpio_get\", \"pin\":%d, \"state\":%d}",
                         pin, state);
                comm_send_json(response, portMAX_DELAY);
            }
            else
            {
                comm_send_json("{\"error\":\"Failed to read GPIO\"}", portMAX_DELAY);
            }
        }
        else
        {
            comm_send_json("{\"error\":\"Missing pin\"}", portMAX_DELAY);
        }
    }
    else if (strcmp(command, "imu_set_data") == 0)
    {
        cJSON *data_obj = cJSON_GetObjectItem(root, "data");

        if (data_obj && cJSON_IsArray(data_obj))
        {
            int array_size = cJSON_GetArraySize(data_obj);
            if (array_size > 0)
            {
                uint8_t *data = malloc(array_size);

                for (int i = 0; i < array_size; i++)
                {
                    cJSON *byte = cJSON_GetArrayItem(data_obj, i);
                    data[i] = (uint8_t)byte->valueint;
                }

                esp_err_t err = imu_proxy_set_data(data, array_size);
                free(data);

                if (err == ESP_OK)
                {
                    comm_send_json("{\"status\":\"imu_data_set\"}", portMAX_DELAY);
                }
                else
                {
                    comm_send_json("{\"error\":\"Failed to set IMU data\"}", portMAX_DELAY);
                }
            }
            else
            {
                comm_send_json("{\"error\":\"No data provided\"}", portMAX_DELAY);
            }
        }
        else
        {
            comm_send_json("{\"error\":\"Missing data array\"}", portMAX_DELAY);
        }
    }
    else
    {
        ESP_LOGW(TAG, "Unknown command: %s", command);
        comm_send_json("{\"error\":\"Unknown command\"}", portMAX_DELAY);
    }

    cJSON_Delete(root);
}