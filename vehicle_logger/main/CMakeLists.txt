idf_component_register(SRCS "main.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES
                        arduino
                        driver
                        TinyGPSPlus
                        esp_wifi
                        nvs_flash
                        esp_http_client
                        esp_event
                        esp_netif
)