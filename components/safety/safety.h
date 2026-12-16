#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "io_ultrasonic.h"

// Test values only. Verify stopping distance on the wheelchair.
#define STOP_DISTANCE_M 2.0f
#define CLEAR_DISTANCE_M 2.2f
#define SAFETY_OBSTACLE  (1U << 0)
#define SAFETY_INVALID   (1U << 1)
#define SAFETY_RESET_READY (1U << 2) // Neutral request accepted; waiting for a separate ARM
#define SAFETY_TIMEOUT   (1U << 3)
#define SAFETY_MODE      (1U << 4)
#define SAFETY_LATCHED   (1U << 5)
#define SAFETY_INHIBITED (1U << 6)

uint8_t safety_check(const ultrasonic_reading_t readings[ULTRASONIC_SENSOR_COUNT],
                     unsigned count, bool timeout, bool mode_valid);

typedef enum {
    MOTION_EVENT_NONE = 0, MOTION_EVENT_MOTORS, MOTION_EVENT_STOP,
    MOTION_EVENT_RESET, MOTION_EVENT_ARM, MOTION_EVENT_NEUTRAL
} motion_event_t;
typedef struct { bool latched, reset_ready; } motion_gate_t;

// Start with {.latched=true}. A STOP/fault/timeout latches zero output.
// A fresh neutral M request (or legacy RESET), then a separate intentional ARM,
// is required. Neutral alone never clears the latch.
void safety_gate_update(motion_gate_t *gate, bool healthy,
                        bool expired_before_poll, bool stop_requested,
                        motion_event_t event);
