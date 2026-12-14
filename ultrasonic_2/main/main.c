#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"

#define SENSOR1_TRIG_GPIO GPIO_NUM_1
#define SENSOR1_ECHO_GPIO GPIO_NUM_2

#define SENSOR2_TRIG_GPIO GPIO_NUM_9
#define SENSOR2_ECHO_GPIO GPIO_NUM_8

#define ECHO_TIMEOUT_US 30000
#define SENSOR_DELAY_MS 65
#define MIN_DISTANCE_M 0.02f
#define MAX_DISTANCE_M 4.0f

static float measure_distance_m(gpio_num_t trig, gpio_num_t echo)
{
    if (gpio_get_level(echo) != 0) {
        return -1.0f;
    }

    // 10 us trigger pulse
    gpio_set_level(trig, 0);
    esp_rom_delay_us(2);
    gpio_set_level(trig, 1);
    esp_rom_delay_us(10);
    gpio_set_level(trig, 0);

    // Wait for ECHO to go HIGH
    int64_t start_wait = esp_timer_get_time();

    while (gpio_get_level(echo) == 0) {
        if (esp_timer_get_time() - start_wait > ECHO_TIMEOUT_US) {
            return -1.0f;
        }
    }

    // Measure time ECHO stays HIGH
    int64_t start_time = esp_timer_get_time();

    while (gpio_get_level(echo) == 1) {
        if (esp_timer_get_time() - start_time > ECHO_TIMEOUT_US) {
            return -1.0f;
        }
    }

    int64_t pulse_duration_us = esp_timer_get_time() - start_time;

    // Speed of sound: 343 m/s = 0.000343 m/us
    // Divide by 2 for round-trip travel
    float distance_m = (pulse_duration_us * 0.000343f) / 2.0f;

    if (distance_m < MIN_DISTANCE_M || distance_m > MAX_DISTANCE_M) {
        return -1.0f;
    }

    return distance_m;
}

void app_main(void)
{
    // Configure both TRIG pins
    gpio_config_t trig_config = {
        .pin_bit_mask =
            (1ULL << SENSOR1_TRIG_GPIO) |
            (1ULL << SENSOR2_TRIG_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    if (gpio_config(&trig_config) != ESP_OK) {
        printf("TRIG configuration failed\n");
        return;
    }

    gpio_set_level(SENSOR1_TRIG_GPIO, 0);
    gpio_set_level(SENSOR2_TRIG_GPIO, 0);

    // Configure both ECHO pins
    gpio_config_t echo_config = {
        .pin_bit_mask =
            (1ULL << SENSOR1_ECHO_GPIO) |
            (1ULL << SENSOR2_ECHO_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    if (gpio_config(&echo_config) != ESP_OK) {
        printf("ECHO configuration failed\n");
        return;
    }

    printf("Two-sensor HC-SR04 test started\n");

    while (1) {

        // Measure Sensor 1
        float distance1 = measure_distance_m(
            SENSOR1_TRIG_GPIO,
            SENSOR1_ECHO_GPIO
        );

        vTaskDelay(pdMS_TO_TICKS(SENSOR_DELAY_MS) + 1);

        // Measure Sensor 2
        float distance2 = measure_distance_m(
            SENSOR2_TRIG_GPIO,
            SENSOR2_ECHO_GPIO
        );

        // Send both distances in meters
        printf("DIST,%.3f,%.3f\n", distance1, distance2);

        vTaskDelay(pdMS_TO_TICKS(SENSOR_DELAY_MS) + 1);
    }
}
