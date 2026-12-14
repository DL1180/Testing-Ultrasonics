#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "io_sabertooth.h"

// Stationary diagnostic only: never request nonzero motor output.
void app_main(void)
{
    ESP_ERROR_CHECK(io_sabertooth_init());
    int64_t next_stop = 0, next_print = 0;
    while (1) {
        int64_t now = esp_timer_get_time();
        if (now >= next_stop) {
            ESP_ERROR_CHECK(io_sabertooth_stop());
            next_stop = now + 20000;
        }
        io_sabertooth_poll();
        if (now >= next_print) {
            sabertooth_readings_t r = io_sabertooth_get();
            const char *names[] = {"Battery V", "M1 A", "M2 A", "M1 C", "M2 C"};
            for (unsigned i = 0; i < 5; i++) {
                if (r.valid_mask & (1U << i))
                    printf("%s=%.1f ", names[i],
                           r.value[i] / (i < 3 ? 10.0 : 1.0));
                else
                    printf("%s=NA ", names[i]);
            }
            printf("\n");
            next_print = now + 500000;
        }
        vTaskDelay(1);
    }
}
