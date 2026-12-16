// Native USB Serial/JTAG, normally /dev/ttyACM0 on Raspberry Pi.
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define COMMS_AUTO_MODE 2
#define COMMS_WHEEL_SCALE 1000
#define COMMS_INVALID_DISTANCE UINT16_MAX

typedef enum {
    PI_CMD_NONE = 0,
    PI_CMD_MOTORS,
    PI_CMD_STOP,
    PI_CMD_RESET,
    PI_CMD_ARM
} pi_cmd_kind_t;

typedef struct {
    pi_cmd_kind_t kind;
    // Signed normalized left/right requests, scaled by 1000.
    int16_t left_milli, right_milli;
} pi_cmd_t;

// Legacy status data retained internally; on the wire, STATUS is ASCII.
typedef struct {
    uint8_t mode, safety_flags, fault_flags;
    uint16_t drive_mv;
    uint8_t saber_valid;
    int16_t saber_value[5];
} full_status_t;

esp_err_t comms_init(void);
void comms_poll(void);
bool comms_get_latest_cmd(pi_cmd_t *out);
bool comms_is_timed_out(void);
esp_err_t comms_set_timeout(uint32_t timeout_ms);

// Sticky within a poll: STOP, RESET, or invalid input requires zero/latch.
bool comms_take_stop_request(void);

// Indexed DIST0,... DIST1,... (metres, invalid -1.000) and STATUS.
esp_err_t comms_send_csv(const float *distances_m, unsigned count,
                        const full_status_t *status);
