#include "safety.h"

uint8_t safety_check(const ultrasonic_reading_t readings[ULTRASONIC_SENSOR_COUNT],
                     unsigned count, bool timeout, bool mode_valid)
{
    static bool obstacle = true;
    bool close = false, all_clear = true, invalid = false;
    if (!count || count > ULTRASONIC_SENSOR_COUNT) return SAFETY_INVALID;
    for (unsigned i = 0; i < count; i++) {
        if (!readings[i].valid ||
            !(readings[i].distance_m >= ULTRASONIC_MIN_DISTANCE_M &&
              readings[i].distance_m <= ULTRASONIC_MAX_DISTANCE_M)) {
            invalid = true;
            all_clear = false;
        } else {
            if (readings[i].distance_m <= STOP_DISTANCE_M) close = true;
            if (readings[i].distance_m < CLEAR_DISTANCE_M) all_clear = false;
        }
    }
    if (close) obstacle = true;
    else if (all_clear) obstacle = false;

    return (obstacle ? SAFETY_OBSTACLE : 0) |
           (invalid ? SAFETY_INVALID : 0) |
           (timeout ? SAFETY_TIMEOUT : 0) |
           (!mode_valid ? SAFETY_MODE : 0);
}

void safety_gate_update(motion_gate_t *gate, bool healthy,
                        bool expired_before_poll, bool stop_requested,
                        motion_event_t event)
{
    if (!healthy || expired_before_poll || stop_requested) {
        gate->latched = true;
        gate->reset_ready = false;
    }
    if (!healthy) return;
    switch (event) {
    case MOTION_EVENT_RESET:
        gate->latched = true;
        gate->reset_ready = true;
        break;
    case MOTION_EVENT_ARM:
        // STOP/RESET in the same poll, or expiration, cannot arm.
        gate->latched = !(gate->latched && gate->reset_ready &&
                          !expired_before_poll && !stop_requested);
        gate->reset_ready = false;
        break;
    case MOTION_EVENT_STOP:
        gate->latched = true;
        gate->reset_ready = false;
        break;
    case MOTION_EVENT_NEUTRAL:
        // A normal (zero) M request can prepare the latch, but never clear it.
        // A STOP or malformed command in this poll must not prepare rearm.
        gate->reset_ready = gate->latched && !stop_requested;
        break;
    case MOTION_EVENT_MOTORS:
        // A nonzero M request cancels any pending rearm. It never arms.
        gate->reset_ready = false;
        break;
    default:
        break;
    }
}
