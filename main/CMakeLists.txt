idf_component_register(SRCS "GATT_MP3.c"
                    INCLUDE_DIRS "."
                    REQUIRES I2S SD_Card Gatt_Gap nvs_flash)
