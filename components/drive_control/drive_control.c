#include "drive_control.h"
#include "drive_config.h"

bool drive_control_ready(void)
{
    return ENABLE_MOTOR_OUTPUT == 1 && WHEEL_SPACING_MM > 0 &&
        LEFT_SPEED_AT_LIMIT_MMPS > 0 && RIGHT_SPEED_AT_LIMIT_MMPS > 0 &&
        MOTOR_OUTPUT_LIMIT > 0 && MOTOR_OUTPUT_LIMIT <= 127 &&
        (MOTOR1_IS_LEFT == 0 || MOTOR1_IS_LEFT == 1) &&
        (MOTOR1_FORWARD_SIGN == 1 || MOTOR1_FORWARD_SIGN == -1) &&
        (MOTOR2_FORWARD_SIGN == 1 || MOTOR2_FORWARD_SIGN == -1) &&
        MAX_LINEAR_MMPS > 0 && MAX_LINEAR_MMPS <= 32767 &&
        MAX_ANGULAR_MRADPS > 0 && MAX_ANGULAR_MRADPS <= 32767;
}

static float magnitude(float x)
{
    return x < 0 ? -x : x;
}

static int16_t round_output(float x)
{
    if (x > MOTOR_OUTPUT_LIMIT) x = MOTOR_OUTPUT_LIMIT;
    if (x < -MOTOR_OUTPUT_LIMIT) x = -MOTOR_OUTPUT_LIMIT;
    return (int16_t)(x >= 0 ? x + 0.5f : x - 0.5f);
}

static float speed_scale(float left, float right)
{
    float left_speed = left * LEFT_SPEED_AT_LIMIT_MMPS;
    float right_speed = right * RIGHT_SPEED_AT_LIMIT_MMPS;
    float estimated_linear = (left_speed + right_speed) * 0.5f;
    float estimated_angular = (right_speed - left_speed) * 1000.0f /
        (WHEEL_SPACING_MM > 0 ? WHEEL_SPACING_MM : 1);
    float scale = 1.0f;
    if (magnitude(estimated_linear) > MAX_LINEAR_MMPS)
        scale = MAX_LINEAR_MMPS / magnitude(estimated_linear);
    if (magnitude(estimated_angular) > MAX_ANGULAR_MRADPS) {
        float turn_scale = MAX_ANGULAR_MRADPS / magnitude(estimated_angular);
        if (turn_scale < scale) scale = turn_scale;
    }
    return scale;
}

void drive_calculate_wheels(int16_t left_milli, int16_t right_milli,
                            int16_t *motor1, int16_t *motor2)
{
    *motor1 = 0;
    *motor2 = 0;
    if (!drive_control_ready() || left_milli < -1000 || left_milli > 1000 ||
        right_milli < -1000 || right_milli > 1000) return;

    // Preserve the left/right ratio while enforcing commissioned limits.
    float left = left_milli / 1000.0f;
    float right = right_milli / 1000.0f;
    float scale = speed_scale(left, right);
    int16_t l = round_output(left * scale * MOTOR_OUTPUT_LIMIT);
    int16_t r = round_output(right * scale * MOTOR_OUTPUT_LIMIT);
    // Rounding to discrete motor commands can cross an estimated limit.
    // Reduce both commands if that happens; truncation moves toward zero.
    const float limit = MOTOR_OUTPUT_LIMIT > 0 ? MOTOR_OUTPUT_LIMIT : 1;
    for (unsigned i = 0; i < 128; ++i) {
        float correction = speed_scale(l / limit, r / limit);
        if (correction >= 1.0f) {
            *motor1 = MOTOR1_FORWARD_SIGN * (MOTOR1_IS_LEFT ? l : r);
            *motor2 = MOTOR2_FORWARD_SIGN * (MOTOR1_IS_LEFT ? r : l);
            return;
        }
        int16_t next_l = (int16_t)(l * correction);
        int16_t next_r = (int16_t)(r * correction);
        if (next_l == l && next_r == r) return; // fail to zero
        l = next_l;
        r = next_r;
    }
}
