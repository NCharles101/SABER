/*
 * tilt.c
 *
 * Complementary filter:
 *   angle = 0.98 * (angle + gyro_rate * dt) + 0.02 * accel_angle
 *
 * The gyro is smooth and fast but slowly drifts.
 * The accelerometer never drifts but is noisy and gets fooled by motion.
 * Blending them gives a clean angle that stays accurate over time.
 */

#include "main.h"
#include "tilt.h"
#include <math.h>

/* ---------------------------------------------------------------------------
 * MOUNTING: set these to match how the MPU6050 sits on YOUR robot. PLEASEEEEEEEEEEEE
 *   ACC_UP    : accel axis pointing up when the robot stands upright
 *               (the one reading about +1000 mg; if it reads -1000, put a minus sign)
 *   ACC_FWD   : accel axis pointing forward (changes most when the robot tips)
 *   GYRO_TILT : gyro axis that changes when the robot tips forward/back
 *   GYRO_SIGN : 1.0f or -1.0f, so the gyro agrees with the accel on direction
 * ------------------------------------------------------------------------- */

 // I hope this makes sense and I am not crazy 

#define ACC_UP(r)      ((float)(r)->az)
#define ACC_FWD(r)     ((float)(r)->ax)
#define GYRO_TILT(r)   ((float)(r)->gy)
#define GYRO_SIGN      (1.0f)

#define ALPHA          0.98f       /* how much to trust the gyro each step */
#define RAD_TO_DEG     57.29578f
#define CAL_SAMPLES    500         /* ~1 second of gyro samples */

static float gyro_bias = 0.0f;     /* raw gyro reading when perfectly still */
static float angle     = 0.0f;     /* current filtered angle, degrees */

float tilt_accel_angle(const imu_raw_t *r)
{
    return atan2f(ACC_FWD(r), ACC_UP(r)) * RAD_TO_DEG;
}

bool tilt_init(void)
{
    imu_raw_t r;
    float sum = 0.0f;
    int   n   = 0;

    /* Average the gyro while still: whatever it reads is its offset error */
    for (int i = 0; i < CAL_SAMPLES; i++)
    {
        if (imu_read(&r))
        {
            sum += GYRO_TILT(&r);
            n++;
        }
        HAL_Delay(2);
    }

    if (n == 0)
        return false;

    gyro_bias = sum / (float)n;

    /* Start the filter at the accel's angle instead of 0 */
    if (!imu_read(&r))
        return false;

    angle = tilt_accel_angle(&r);
    return true;
}

float tilt_update(const imu_raw_t *r, float dt)
{
    float rate = GYRO_SIGN * (GYRO_TILT(r) - gyro_bias) / IMU_GYRO_LSB_PER_DPS;

    angle = ALPHA * (angle + rate * dt) + (1.0f - ALPHA) * tilt_accel_angle(r);

    return angle;
}
