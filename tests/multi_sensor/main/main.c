#include <stdio.h>
#include "io_ultrasonic.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "../../../main/config.h"
#define SENSOR_COUNT INSTALLED_SENSORS

void app_main(void)
{
    ESP_ERROR_CHECK(io_ultrasonic_init(SENSOR_COUNT));
    int64_t next_print = esp_timer_get_time() + 150000;
    while (1) {
        io_ultrasonic_update();
        int64_t now = esp_timer_get_time();
        if (now >= next_print) {
            for (unsigned i = 0; i < SENSOR_COUNT; ++i) {
                ultrasonic_reading_t r = {0};
                io_ultrasonic_get(i, &r);
                printf("DIST%u,%.3f\n", i, r.valid ? r.distance_m : -1.0f);
            }
            next_print = now + 150000;
        }
        vTaskDelay(1);
    }
}
