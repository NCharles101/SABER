/*
 * tilt.h
 *
 * Turns raw MPU6050 readings into the robot's forward/back tilt angle
 * Pretty cool right? I think so. . . Maybe
 * using a complementary filter (gyro for fast changes, accel for long-term truth).
 */

#ifndef TILT_H
#define TILT_H

#include <stdbool.h>
#include "imu.h"

/* Measures gyro offset (robot must be still) and sets the starting angle. */
bool  tilt_init(void);

/* Feeds in one new reading. dt = seconds since the last call.
   Returns the filtered tilt angle in degrees (0 = upright). */
float tilt_update(const imu_raw_t *r, float dt);

/* Angle from the accelerometer alone (noisy, for testing/comparison). */
float tilt_accel_angle(const imu_raw_t *r);

#endif /* TILT_H */
