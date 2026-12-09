/*
 * imu.h
 *
 * Minimal MPU6050 driver for the Saber balancing robot. I love it's name so much
 * Uses the HAL I2C handle hi2c1 created by CubeMX.
 */

#ifndef IMU_H
#define IMU_H

#include <stdint.h>
#include <stdbool.h>

/* Scale factors for the ranges set in imu_init() */
#define IMU_ACCEL_LSB_PER_G    8192.0f   /* +/-4 g        */
#define IMU_GYRO_LSB_PER_DPS   65.5f     /* +/-500 deg/s  */

/* One reading from the sensor, raw values */
typedef struct {
    int16_t ax, ay, az;   /* accelerometer */
    int16_t gx, gy, gz;   /* gyroscope     */
} imu_raw_t;

/* Wakes up and configures the MPU6050. Returns true if it worked. */
bool imu_init(void);

/* Reads accel + gyro in one go. Returns true if it worked. */
bool imu_read(imu_raw_t *out);

#endif /* IMU_H */
