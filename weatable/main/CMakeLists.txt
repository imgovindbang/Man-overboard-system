# idf_component_register(
#     SRCS
#         "main.c"
#         "mpu6050.c"
#         "lora.c"

#     INCLUDE_DIRS "."

#     PRIV_REQUIRES
#         esp_driver_i2c
#         esp_driver_spi
#         esp_driver_gpio
#         esp_adc
#         esp_timer
# )


idf_component_register(
    SRCS
        "main.c"
        "lora.c"

    INCLUDE_DIRS "."

    PRIV_REQUIRES
        esp_driver_gpio
        esp_driver_spi
        esp_timer
)