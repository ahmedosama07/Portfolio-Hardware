# firmware/main/CMakeLists.txt
idf_component_register(
    SRCS 
        "main.c"
        "comm_manager.c"
        "twai_manager.c"
        "uart_manager.c"
        "i2c_manager.c"
        "spi_manager.c"
        "gpio_manager.c"
        "gps_proxy.c"
        "imu_proxy.c"
        "sd_proxy.c"
        "logger.c"
    INCLUDE_DIRS "."
    REQUIRES 
        driver
        esp_timer
        nvs_flash
        fatfs
        json
)