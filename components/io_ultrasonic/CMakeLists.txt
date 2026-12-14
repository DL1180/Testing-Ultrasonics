idf_component_register(
    SRCS "io_ultrasonic.c"
    INCLUDE_DIRS "."
    REQUIRES esp_driver_gpio esp_timer esp_rom
)
