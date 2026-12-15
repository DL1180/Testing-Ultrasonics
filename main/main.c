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

// Autonomous control path; physical output gated by commissioning configuration.
#include "config.h"
_Static_assert(INSTALLED_SENSORS >= 1 && INSTALLED_SENSORS <= ULTRASONIC_SENSOR_COUNT, "Invalid sensor count");
#define AUTO_MODE 2

void app_main(void)
{
    bool motor_ok = io_sabertooth_init() == ESP_OK;
    bool us_ok = io_ultrasonic_init(INSTALLED_SENSORS) == ESP_OK;
    ESP_ERROR_CHECK(comms_init());
    ESP_ERROR_CHECK(comms_set_timeout(250));

    pi_cmd_t latest = {0};
    bool latched = true;
    bool reset_seen = false;
    int16_t m1 = 0, m2 = 0;
    int64_t next_motor = 0, next_status = 0;
    while (1) {
        if (comms_is_timed_out()) { latched = true; reset_seen = false; }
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
                                     timeout, latest.mode == AUTO_MODE);
        sabertooth_readings_t fb = motor_ok ? io_sabertooth_get() : (sabertooth_readings_t){0};
        bool healthy = !flags && motor_ok && us_ok && fb.valid_mask == 31 &&
                       HARDWARE_COMMISSIONED && drive_control_ready();
        bool enabled = latest.flags & CMD_ENABLE_MOTORS;
        bool reset = latest.flags & CMD_RESET_STOP;
        bool zero = latest.linear_mmps == 0 && latest.angular_milliradps == 0;
        if (!healthy || stop || (fresh && (!enabled || reset))) {
            latched = true;
            reset_seen = false;
        }
        // Reset is a separate zero, disabled command. A later enabled zero
        // command arms the controller; a subsequent command may request motion.
        if (fresh && healthy && reset && !enabled && zero)
            reset_seen = true;
        if (fresh && healthy && enabled && !reset && zero && reset_seen && !stop) {
            latched = false;
            reset_seen = false;
        }
        if (fresh && reset_seen && !(reset && !enabled && zero) &&
            !(enabled && !reset && zero && !stop))
            reset_seen = false;
        bool was_moving = m1 != 0 || m2 != 0;
        m1 = m2 = 0;
        if (healthy && enabled && !reset && !latched)
            drive_calculate(latest.linear_mmps, latest.angular_milliradps, &m1, &m2);

        int64_t now = esp_timer_get_time();
        if (now >= next_motor || stop || (was_moving && !m1 && !m2)) {
            if (motor_ok && io_sabertooth_set_motors(m1, m2) != ESP_OK) {
                motor_ok = false;
                latched = true;
                (void)io_sabertooth_stop();
            }
            next_motor = now + 20000;
        }
        if (motor_ok) io_sabertooth_poll();

        if (now >= next_status) {
            full_status_t s = {0};
            s.mode = AUTO_MODE;
            s.safety_flags = flags | ((!healthy || !enabled || reset || latched) ? SAFETY_INHIBITED : 0) |
                             (latched ? SAFETY_LATCHED : 0);
            s.fault_flags = (!motor_ok ? 1U : 0U) | (!us_ok ? 4U : 0U);
            s.drive_soc = 255;
            for (unsigned i = 0; i < 8; ++i) {
                s.distance_mm[i] = COMMS_INVALID_DISTANCE;
                s.age_ms[i] = UINT16_MAX;
                if (i < ULTRASONIC_SENSOR_COUNT && us[i].valid) {
                    s.distance_mm[i] =
                        (uint16_t)(us[i].distance_m * 1000.0f + 0.5f);
                    s.age_ms[i] =
                        (uint16_t)((now - us[i].measured_us) / 1000);
                }
            }
            sabertooth_readings_t feedback =
                motor_ok ? io_sabertooth_get() : (sabertooth_readings_t){0};
            s.saber_valid = feedback.valid_mask;
            if ((feedback.valid_mask & 1) && feedback.value[0] >= 0 && feedback.value[0] <= 655)
                s.drive_mv = (uint16_t)(feedback.value[0] * 100);
            if (feedback.valid_mask != 31) s.fault_flags |= 8;
            for (unsigned i = 0; i < 5; ++i)
                s.saber_value[i] = feedback.value[i];
            float distances_m[INSTALLED_SENSORS];
            for (unsigned i = 0; i < INSTALLED_SENSORS; ++i)
                distances_m[i] = us[i].valid ? us[i].distance_m : -1.0f;
            (void)comms_send_csv(distances_m, INSTALLED_SENSORS, &s);
            next_status = now + 100000;
        }
        vTaskDelay(1);
    }
}
