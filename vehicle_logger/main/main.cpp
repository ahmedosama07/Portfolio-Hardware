#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <inttypes.h>

// ESP-IDF includes first
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "driver/twai.h"
#include "driver/uart.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_sleep.h"
#include "nvs_flash.h"

// Include http_client AFTER Arduino to avoid conflicts
// Arduino components for SD card
#include "Arduino.h"

// Workaround for INADDR_NONE conflict between lwip and Arduino
#ifdef INADDR_NONE
#undef INADDR_NONE
#endif

#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "TinyGPS++.h"

// Now include http_client after Arduino headers
#include "esp_http_client.h"

#include "esp_log.h"
#include <stdarg.h>

// Strong implementation to override the weak symbols
void __wrap_esp_log_write(esp_log_level_t level, const char *tag, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    esp_log_writev(level, tag, format, args);
    va_end(args);
}

void __wrap_esp_log_writev(esp_log_level_t level, const char *tag, const char *format, va_list args)
{
    // Call the original function
    esp_log_writev(level, tag, format, args);
}

static const char *TAG = "CAN_GPS_LOGGER";

// CAN Configuration
#define TX_GPIO_NUM GPIO_NUM_5
#define RX_GPIO_NUM GPIO_NUM_4

// Button
#define BUTTON_PIN GPIO_NUM_23

// GPS UART
#define GPS_UART_NUM UART_NUM_2
#define GPS_RX_PIN GPIO_NUM_16
#define GPS_TX_PIN GPIO_NUM_17
#define GPS_BAUD_RATE 9600
#define GPS_BUF_SIZE 1024

// SD Card (HSPI)
#define HSPI_MISO 12
#define HSPI_MOSI 13
#define HSPI_SCLK 14
#define HSPI_SS 15

// WiFi credentials
#define WIFI_SSID "DBAS"
#define WIFI_PASSWORD "5alifaDR"
// #define SERVER_URL "http://dbaspi.local:5000/upload"
#define SERVER_URL "http://ahmed-Lenovo-Legion-5-15IMH05H.local:5000/upload"
// GPS home location
#define HOME_LAT 31.234337
#define HOME_LNG 29.969751
#define HOME_RADIUS 50.0

// Timing intervals
#define GPS_LOG_INTERVAL_MS 1000
#define CAN_LOG_INTERVAL_MS 950

// Maximum JSON chunk size for upload
#define MAX_CHUNK_SIZE 1024

// OBD2 PIDs
static const uint16_t obd2_requests[] = {0x0D, 0x04, 0x10, 0x0C, 0x11};
#define OBD2_REQUEST_COUNT (sizeof(obd2_requests) / sizeof(obd2_requests[0]))

// CAN queue size
#define CAN_QUEUE_SIZE 100

// Global variables
static TinyGPSPlus gps;
static SPIClass *hspi = NULL;
static String dataFileName = "/carData.txt";
static String vin = "12345";
static bool isHome = true;
static bool returnedHome = false;
static bool uploadSuccess = true;
static TickType_t lastGPSLogTime = 0;
static QueueHandle_t can_data_queue;
static SemaphoreHandle_t can_mutex;
static float latest_pid_values[OBD2_REQUEST_COUNT] = {0};
static bool pid_values_updated[OBD2_REQUEST_COUNT] = {false};

// CAN data structure
typedef struct {
    uint16_t pid;
    uint32_t timestamp;
    uint8_t data[8];
    uint8_t data_length;
} can_data_t;

// Function prototypes
// Don't declare app_main - Arduino core provides it
static void init_gpio(void);
static void init_uart_gps(void);
static void init_twai(void);
static void init_sd_card(void);
static void init_wifi(void);
static void can_reading_task(void *pvParameters);
static void gps_task(void *pvParameters);
static void can_task(void *pvParameters);
static void button_task(void *pvParameters);
static void send_obd2_requests(void);
static void send_can_request(uint16_t pid);
static void drain_can_queue(void);
static void check_can_errors(void);
static double distance_between(double lat1, double lon1, double lat2, double lon2);
static void connect_to_wifi(void);
static void log_can_data_to_sd(void);
static void upload_file_to_server(String filename);
static void send_json_chunk(String jsonChunk);
static esp_err_t http_event_handler(esp_http_client_event_t *evt);

void setup()
{
    Serial.begin(115200);
    delay(1000);
    Serial.println("Starting ESP-IDF CAN GPS Logger...");

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize components
    init_gpio();
    init_uart_gps();
    init_twai();
    init_sd_card();
    init_wifi();

    // Create/open data file
    if (!SD.exists(dataFileName))
    {
        File dataFile = SD.open(dataFileName, FILE_WRITE);
        if (dataFile)
        {
            dataFile.print("&\n");
            dataFile.close();
        }
        else
        {
            ESP_LOGE(TAG, "Error opening file on SD card!");
        }
    }
    else
    {
        File dataFile = SD.open(dataFileName, FILE_APPEND);
        if (dataFile)
        {
            dataFile.print("&\n");
            dataFile.close();
        }
        else
        {
            ESP_LOGE(TAG, "Error opening file on SD card!");
        }
    }

    can_data_queue = xQueueCreate(CAN_QUEUE_SIZE, sizeof(can_data_t));
    can_mutex = xSemaphoreCreateMutex();

    xTaskCreate(can_reading_task, "can_reading_task", 4096, NULL, 7, NULL);
    xTaskCreate(gps_task, "gps_task", 8192, NULL, 6, NULL);
    xTaskCreate(can_task, "can_task", 4096, NULL, 5, NULL);
    xTaskCreate(button_task, "button_task", 4096, NULL, 4, NULL);

    ESP_LOGI(TAG, "Setup complete");
}

void loop()
{
    // Empty - using FreeRTOS tasks
    vTaskDelay(pdMS_TO_TICKS(1000));
}

static void init_gpio(void)
{
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << BUTTON_PIN);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&io_conf);
}

static void init_uart_gps(void)
{
    uart_config_t uart_config = {};
    uart_config.baud_rate = GPS_BAUD_RATE;
    uart_config.data_bits = UART_DATA_8_BITS;
    uart_config.parity = UART_PARITY_DISABLE;
    uart_config.stop_bits = UART_STOP_BITS_1;
    uart_config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart_config.source_clk = UART_SCLK_DEFAULT;

    ESP_ERROR_CHECK(uart_driver_install(GPS_UART_NUM, GPS_BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(GPS_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(GPS_UART_NUM, GPS_TX_PIN, GPS_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

static void init_twai(void)
{
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(TX_GPIO_NUM, RX_GPIO_NUM, TWAI_MODE_NORMAL);
    g_config.rx_queue_len = 2000;
    g_config.tx_queue_len = 1000;
    g_config.alerts_enabled = true; // Enable alerts for queue status

    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    ESP_ERROR_CHECK(twai_driver_install(&g_config, &t_config, &f_config));
    ESP_ERROR_CHECK(twai_start());

    ESP_LOGI(TAG, "TWAI driver started");
}

static void init_sd_card(void)
{
    hspi = new SPIClass(HSPI);
    hspi->begin(HSPI_SCLK, HSPI_MISO, HSPI_MOSI, HSPI_SS);

    if (!SD.begin(HSPI_SS, *hspi))
    {
        ESP_LOGE(TAG, "SD Card Mount Failed");
        return;
    }
    ESP_LOGI(TAG, "SD Card initialized on HSPI");
}

static void init_wifi(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
}

static void can_reading_task(void *pvParameters) {
    twai_message_t message;
    can_data_t can_data;
    
    while (1) {
        if (twai_receive(&message, pdMS_TO_TICKS(10)) == ESP_OK) {
            // Store the CAN message
            can_data.timestamp = xTaskGetTickCount();
            can_data.data_length = message.data_length_code;
            memcpy(can_data.data, message.data, message.data_length_code);
            
            // If it's an OBD2 response, extract PID
            if (message.identifier == 0x7E8 && message.data_length_code >= 3) {
                can_data.pid = message.data[2];
            } else {
                can_data.pid = 0xFFFF; // Mark as non-OBD2
            }
            
            // Add to queue (non-blocking)
            xQueueSend(can_data_queue, &can_data, 0);
        }
        
        // Check for queue overflow and drain if needed
        check_can_errors();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void gps_task(void *pvParameters)
{
    uint8_t data[128];

    while (1)
    {
        int len = uart_read_bytes(GPS_UART_NUM, data, sizeof(data) - 1, pdMS_TO_TICKS(20));

        if (len > 0)
        {
            for (int i = 0; i < len; i++)
            {
                gps.encode(data[i]);
            }
        }

        TickType_t currentTime = xTaskGetTickCount();
        if ((currentTime - lastGPSLogTime) >= pdMS_TO_TICKS(GPS_LOG_INTERVAL_MS))
        {
            lastGPSLogTime = currentTime;

            if ((gps.location.isValid() && gps.time.isValid()))
            {
                double latitude = gps.location.lat();
                double longitude = gps.location.lng();
                double altitude = gps.altitude.meters();

                Serial.printf("Lat: %.6f, Lon: %.6f, Alt: %.2f\n", latitude, longitude, altitude);
                Serial.printf("Time: %02d:%02d:%02d.%02d\n",
                              gps.time.hour(), gps.time.minute(), gps.time.second(), gps.time.centisecond());

                // Log GPS data to SD card
                File dataFile = SD.open(dataFileName, FILE_APPEND);
                if (dataFile)
                {
                    dataFile.printf("%04d-%02d-%02d %02d:%02d:%02d,%.6f,%.6f,%.2f",
                                    gps.date.year(), gps.date.month(), gps.date.day(),
                                    gps.time.hour(), gps.time.minute(), gps.time.second(),
                                    latitude, longitude, altitude);
                    dataFile.close();
                }
                else
                {
                    ESP_LOGE(TAG, "Error writing to SD card!");
                }

                 // Log CAN data from queue
                log_can_data_to_sd();
                
                // Send new OBD2 requests
                send_obd2_requests();

                // Add newline after all data
                File df = SD.open(dataFileName, FILE_APPEND);
                if (df)
                {
                    df.print("\n");
                    df.close();
                }

                // Check distance to home
                double distanceToHome = distance_between(latitude, longitude, HOME_LAT, HOME_LNG);
                Serial.printf("Distance to home: %.2f m\n", distanceToHome);

                if (distanceToHome < HOME_RADIUS && !isHome)
                {
                    isHome = true;
                    returnedHome = true;
                    ESP_LOGI(TAG, "Arrived home");
                }
                else if (distanceToHome > HOME_RADIUS)
                {
                    isHome = false;
                    returnedHome = false;
                }

                if (returnedHome)
                {
                    connect_to_wifi();
                    upload_file_to_server(dataFileName);
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void can_task(void *pvParameters)
{
    while (1)
    {
        check_can_errors();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static void button_task(void *pvParameters)
{
    while (1)
    {
        if (gpio_get_level(BUTTON_PIN) == 1)
        {
            ESP_LOGI(TAG, "Button pressed - uploading file");
            connect_to_wifi();
            upload_file_to_server(dataFileName);
            vTaskDelay(pdMS_TO_TICKS(1000)); // Debounce
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static void send_obd2_requests(void) {
    for (int i = 0; i < OBD2_REQUEST_COUNT; i++) {
        send_can_request(obd2_requests[i]);
        vTaskDelay(pdMS_TO_TICKS(20)); // Small delay between requests
    }
}

static void send_can_request(uint16_t pid)
{
    twai_message_t message;
    message.identifier = 0x7DF;
    message.data_length_code = 8;
    message.extd = 0;
    message.rtr = 0;
    message.data[0] = 0x02;
    message.data[1] = 0x01;
    message.data[2] = (uint8_t)pid;
    message.data[3] = 0x00;
    message.data[4] = 0x00;
    message.data[5] = 0x00;
    message.data[6] = 0x00;
    message.data[7] = 0x00;

    if (twai_transmit(&message, pdMS_TO_TICKS(1000)) == ESP_OK)
    {
        Serial.printf("Sent OBD2 Request: 0x%02X\n", pid);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to send CAN message");
    }
}

static void log_can_data_to_sd(void) {
    can_data_t can_data;
    
    // Reset update flags
    memset(pid_values_updated, 0, sizeof(pid_values_updated));
    
    // Process all available CAN messages in queue and keep only the latest values
    int processed_count = 0;
    while (xQueueReceive(can_data_queue, &can_data, 0) == pdTRUE && processed_count < 100) {
        processed_count++;
        
        // Only process OBD2 responses
        if (can_data.pid != 0xFFFF) {
            // Find which PID this is in our request list
            for (int i = 0; i < OBD2_REQUEST_COUNT; i++) {
                if (obd2_requests[i] == can_data.pid) {
                    // Update the latest value for this PID
                    switch (can_data.pid) {
                        case 0x0D: // Vehicle speed
                            latest_pid_values[i] = (int)can_data.data[3];
                            break;
                        case 0x04: // Engine load
                            latest_pid_values[i] = (int)can_data.data[3] / 2.55;
                            break;
                        case 0x10: // Mass airflow
                            latest_pid_values[i] = ((int)can_data.data[3] * 256 + (int)can_data.data[4]) / 100;
                            break;
                        case 0x0C: // Engine speed
                            latest_pid_values[i] = ((int)can_data.data[3] * 256 + (int)can_data.data[4]) / 4;
                            break;
                        case 0x11: // Throttle position
                            latest_pid_values[i] = ((int)can_data.data[3] * 100) / 255;
                            break;
                    }
                    pid_values_updated[i] = true;
                    break;
                }
            }
        }
    }
    
    // Now log only the latest values to SD card
    File dataFile = SD.open(dataFileName, FILE_APPEND);
    if (!dataFile) {
        ESP_LOGE(TAG, "Error opening file for CAN data");
        return;
    }
    
    for (int i = 0; i < OBD2_REQUEST_COUNT; i++) {
        dataFile.print(",");
        if (pid_values_updated[i]) {
            dataFile.print(latest_pid_values[i]);
        } else {
            dataFile.print("N/A"); // No update for this PID
        }
    }
    
    dataFile.close();
    
    if (processed_count > 0) {
        ESP_LOGI(TAG, "Processed %d CAN messages, logged %d PIDs", processed_count, OBD2_REQUEST_COUNT);
    }
}

static void drain_can_queue(void)
{
    twai_message_t message;
    int drained_count = 0;
    const int max_drain = 200; // Don't drain forever

    // Quickly drain the queue without processing
    for (int i = 0; i < max_drain; i++)
    {
        if (twai_receive(&message, pdMS_TO_TICKS(1)) != ESP_OK)
        {
            break; // No more messages
        }
        drained_count++;
    }

    if (drained_count > 0)
    {
        ESP_LOGW(TAG, "Drained %d CAN messages from queue", drained_count);
    }
}

static void check_can_errors(void)
{
    twai_status_info_t status_info;
    twai_get_status_info(&status_info);

    if (status_info.state == TWAI_STATE_BUS_OFF)
    {
        ESP_LOGW(TAG, "Bus-off state detected, recovering...");
        twai_initiate_recovery();
    }

     if (status_info.msgs_to_rx > 1800) {
        ESP_LOGE(TAG, "RX queue critical! %d messages - draining", status_info.msgs_to_rx);
        drain_can_queue();
    } else if (status_info.msgs_to_rx > 1500) {
        ESP_LOGW(TAG, "RX queue very high: %d messages", status_info.msgs_to_rx);
        drain_can_queue();
    } else if (status_info.msgs_to_rx > 1000) {
        ESP_LOGI(TAG, "RX queue high: %d messages", status_info.msgs_to_rx);
        // Don't drain yet, just warn
    }
    
    // Log other error states
    if (status_info.tx_error_counter > 0 || status_info.rx_error_counter > 0) {
        ESP_LOGW(TAG, "CAN errors - TX: %d, RX: %d", 
                 status_info.tx_error_counter, status_info.rx_error_counter);
    }
}

static double distance_between(double lat1, double lon1, double lat2, double lon2)
{
    return TinyGPSPlus::distanceBetween(lat1, lon1, lat2, lon2);
}

static void connect_to_wifi(void)
{
    esp_wifi_disconnect();

    wifi_config_t wifi_config = {};
    strcpy((char *)wifi_config.sta.ssid, WIFI_SSID);
    strcpy((char *)wifi_config.sta.password, WIFI_PASSWORD);

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect());

    ESP_LOGI(TAG, "Connecting to WiFi...");

    int retry = 0;
    while (retry < 20)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        wifi_ap_record_t ap_info;
        if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK)
        {
            ESP_LOGI(TAG, "WiFi connected!");
            return;
        }
        retry++;
    }

    ESP_LOGE(TAG, "Failed to connect to WiFi");
}

static void upload_file_to_server(String filename)
{
    File file = SD.open(filename);
    if (!file)
    {
        ESP_LOGE(TAG, "Failed to open file");
        return;
    }

    String sessionID = "";
    String json = "{\"session_id\":";
    bool isNewSession = false;
    bool newTrip = true;
    String data = "";

    while (file.available())
    {
        char c = file.read();

        if (c == '&' || !file.available() || (c == '\n' && (data.length() > MAX_CHUNK_SIZE)))
        {
            if (data != "")
            {
                json += "\"" + sessionID + "\"" + ",\"newTrip\":" + (newTrip ? "true" : "false") +
                        ",\"VIN\":\"" + vin + "\"" + ",\"data\":\"" + data + "\"}";
                uploadSuccess = true;
                send_json_chunk(json);
                json = "{\"session_id\":";
                newTrip = false;
            }
            if (c == '&')
            {
                isNewSession = true;
                sessionID = "";
                newTrip = true;
            }
            data = "";
        }
        else if (isNewSession && c != ',')
        {
            if (c != '\n')
            {
                sessionID += c;
                data += c;
            }
        }
        else if (isNewSession && c == ',')
        {
            data += c;
            isNewSession = false;
        }
        else if (c == '\n')
        {
            if (data != "")
            {
                data += "\\n";
            }
        }
        else
        {
            data += c;
        }
    }

    file.close();

    if (uploadSuccess)
    {
        if (SD.remove(filename))
        {
            ESP_LOGI(TAG, "File deleted successfully!");
            esp_deep_sleep_start();
        }
        else
        {
            ESP_LOGE(TAG, "Failed to delete file!");
        }
    }
}

static void send_json_chunk(String jsonChunk)
{
    esp_http_client_config_t config = {};
    config.url = SERVER_URL;
    config.event_handler = http_event_handler;
    config.method = HTTP_METHOD_POST;

    esp_http_client_handle_t client = esp_http_client_init(&config);

    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, jsonChunk.c_str(), jsonChunk.length());

    esp_err_t err = esp_http_client_perform(client);

    if (err == ESP_OK)
    {
        int status_code = esp_http_client_get_status_code(client);
        ESP_LOGI(TAG, "HTTP POST Status = %d", status_code);
        if (status_code != 200)
        {
            uploadSuccess = false;
        }
    }
    else
    {
        ESP_LOGE(TAG, "HTTP POST request failed: %s", esp_err_to_name(err));
        uploadSuccess = false;
    }

    esp_http_client_cleanup(client);
}

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ON_DATA:
        if (!esp_http_client_is_chunked_response(evt->client))
        {
            Serial.printf("Server response: %.*s\n", evt->data_len, (char *)evt->data);
        }
        break;
    default:
        break;
    }
    return ESP_OK;
}
