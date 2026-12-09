/*
 * imu.h
 *
 * Minimal MPU6050 driver for the Saber balancing robot.
 * Uses the HAL I2C handle hi2c1 created by CubeMX (I2C1 on PB6/PB7).
 * 
 * Trying to fix IMU stuck bug due to giving up instantly. I need a panick button
 * 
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

/* Wakes up and configures the MPU6050. Retries and unsticks the I2C bus
   if needed. Returns true if it worked. */
bool imu_init(void);

/* Reads accel + gyro in one go. Returns true if it worked. */
bool imu_read(imu_raw_t *out);

/* If imu_init() failed, which step failed:
   1 = no answer from the sensor (wiring/power/stuck bus)
   2 = answered, but WHO_AM_I was not 0x68 (see imu_who_am_i())
   3 = reset/wake-up write failed
   4 = filter write failed
   5 = range writes failed
   0 = no failure */
uint8_t imu_fail_step(void);

/* Last WHO_AM_I value read (0x68 = genuine MPU6050) */
uint8_t imu_who_am_i(void);

#endif /* IMU_H */
