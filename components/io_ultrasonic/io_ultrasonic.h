#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// One to four direct-wired sensors. Only the sensor count differs between tests.
#define ULTRASONIC_SENSOR_COUNT 4
#define ULTRASONIC_MIN_DISTANCE_M 0.02f
#define ULTRASONIC_MAX_DISTANCE_M 4.0f
typedef struct {
    float distance_m;
    bool valid;
    int64_t measured_us;
} ultrasonic_reading_t;

esp_err_t io_ultrasonic_init(unsigned count);
void io_ultrasonic_update(void);
bool io_ultrasonic_get(unsigned index, ultrasonic_reading_t *out);
bool io_ultrasonic_is_ready(void);
