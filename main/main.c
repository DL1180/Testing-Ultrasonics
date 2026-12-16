#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "comms.h"
#include "io_ultrasonic.h"
#include "io_sabertooth.h"
#include "drive_control.h"
#include "safety.h"
#include "config.h"

_Static_assert(INSTALLED_SENSORS >= 1 && INSTALLED_SENSORS <= ULTRASONIC_SENSOR_COUNT,
               "Invalid sensor count");

static motion_event_t to_event(const pi_cmd_t *cmd)
{
    switch (cmd->kind) {
    case PI_CMD_MOTORS:
        return (!cmd->left_milli && !cmd->right_milli) ?
            MOTION_EVENT_NEUTRAL : MOTION_EVENT_MOTORS;
    case PI_CMD_STOP: return MOTION_EVENT_STOP;
    case PI_CMD_RESET: return MOTION_EVENT_RESET;
    case PI_CMD_ARM: return MOTION_EVENT_ARM;
    default: return MOTION_EVENT_NONE;
    }
}

void app_main(void)
{
    bool motor_ok = io_sabertooth_init() == ESP_OK;
    bool us_ok = io_ultrasonic_init(INSTALLED_SENSORS) == ESP_OK;
    ESP_ERROR_CHECK(comms_init());
    ESP_ERROR_CHECK(comms_set_timeout(250));

    pi_cmd_t latest = {0};
    motion_gate_t gate = {.latched=true};
    int16_t m1 = 0, m2 = 0;
    int64_t next_motor = 0, next_status = 0;
    while (1) {
        bool expired_before_poll = comms_is_timed_out();
        comms_poll();
        bool stop = comms_take_stop_request();
        pi_cmd_t cmd;
        bool fresh = comms_get_latest_cmd(&cmd);
        if (fresh) latest = cmd;

        if (us_ok) io_ultrasonic_update();
        us_ok = io_ultrasonic_is_ready();
        ultrasonic_reading_t us[ULTRASONIC_SENSOR_COUNT] = {0};
        for (unsigned i = 0; i < INSTALLED_SENSORS; ++i)
            io_ultrasonic_get(i, &us[i]);

        bool timeout = comms_is_timed_out();
        uint8_t flags = safety_check(us, INSTALLED_SENSORS,
                                     timeout, latest.kind != PI_CMD_NONE);
        sabertooth_readings_t fb = motor_ok ? io_sabertooth_get() : (sabertooth_readings_t){0};
        bool healthy = !flags && motor_ok && us_ok && fb.valid_mask == 31 &&
                       HARDWARE_COMMISSIONED && drive_control_ready();
        safety_gate_update(&gate, healthy, expired_before_poll, stop,
                           fresh ? to_event(&cmd) : MOTION_EVENT_NONE);

        bool was_moving = m1 != 0 || m2 != 0;
        m1 = m2 = 0;
        // ARM is a zero command. Only subsequent fresh wheel traffic may move.
        if (healthy && !gate.latched && latest.kind == PI_CMD_MOTORS)
            drive_calculate_wheels(latest.left_milli,latest.right_milli,&m1,&m2);

        int64_t now = esp_timer_get_time();
        if (now >= next_motor || stop || (was_moving && !m1 && !m2)) {
            if (motor_ok && io_sabertooth_set_motors(m1, m2) != ESP_OK) {
                motor_ok = false;
                gate.latched = true;
                gate.reset_ready = false;
                (void)io_sabertooth_stop();
            }
            next_motor = now + 20000;
        }
        if (motor_ok) io_sabertooth_poll();

        if (now >= next_status) {
            full_status_t s = {0};
            s.mode = COMMS_AUTO_MODE;
            s.safety_flags = flags |
                ((!healthy || !motor_ok || gate.latched) ? SAFETY_INHIBITED : 0) |
                (gate.latched ? SAFETY_LATCHED : 0) |
                (gate.reset_ready ? SAFETY_RESET_READY : 0);
            s.fault_flags = (!motor_ok ? 1U : 0U) | (!us_ok ? 4U : 0U);
            sabertooth_readings_t feedback =
                motor_ok ? io_sabertooth_get() : (sabertooth_readings_t){0};
            s.saber_valid = feedback.valid_mask;
            if ((feedback.valid_mask & 1) && feedback.value[0] >= 0 && feedback.value[0] <= 655)
                s.drive_mv = (uint16_t)(feedback.value[0] * 100);
            if (feedback.valid_mask != 31) s.fault_flags |= 8;
            for (unsigned i = 0; i < 5; ++i) s.saber_value[i] = feedback.value[i];
            float distances_m[INSTALLED_SENSORS];
            for (unsigned i = 0; i < INSTALLED_SENSORS; ++i)
                distances_m[i] = us[i].valid ? us[i].distance_m : -1.0f;
            (void)comms_send_csv(distances_m, INSTALLED_SENSORS, &s);
            next_status = now + 100000;
        }
        vTaskDelay(1);
    }
}
