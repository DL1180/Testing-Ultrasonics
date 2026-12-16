#pragma once
#include <stdbool.h>
#include <stdint.h>

bool drive_control_ready(void);
// Individual normalized left/right requests, signed thousandths [-1000,1000].
void drive_calculate_wheels(int16_t left_milli, int16_t right_milli,
                            int16_t *motor1, int16_t *motor2);
