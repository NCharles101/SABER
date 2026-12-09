/*
 * imu.c
 *
 * Minimal MPU6050 driver for the Saber balancing robot.
 */

#include "main.h"
#include "imu.h"

/* I2C address: 0x68 when AD0 is low/unconnected. HAL wants it shifted left. */
#define IMU_ADDR          (0x68u << 1)
#define IMU_TIMEOUT_MS    10u

/* The only MPU6050 registers this driver needs */
#define REG_CONFIG        0x1Au   /* digital low-pass filter      */
#define REG_GYRO_CONFIG   0x1Bu   /* gyro full-scale range        */
#define REG_ACCEL_CONFIG  0x1Cu   /* accel full-scale range       */
#define REG_ACCEL_XOUT_H  0x3Bu   /* first data register          */
#define REG_PWR_MGMT_1    0x6Bu   /* sleep / reset / clock source */
#define REG_WHO_AM_I      0x75u   /* should read 0x68             */

extern I2C_HandleTypeDef hi2c1;

static bool write_reg(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1, IMU_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &value, 1, IMU_TIMEOUT_MS) == HAL_OK;
}

static bool read_regs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1, IMU_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                            buf, len, IMU_TIMEOUT_MS) == HAL_OK;
}

/* Combines a high byte and low byte into a signed 16-bit value */
static int16_t to_int16(const uint8_t *p)
{
    return (int16_t)((p[0] << 8) | p[1]);
}

bool imu_init(void)
{
    uint8_t id = 0;

    /* 1. Is the sensor there? */
    if (!read_regs(REG_WHO_AM_I, &id, 1) || id != 0x68)
        return false;

    /* 2. Reset it, then wake it up using the gyro's clock (more stable) */
    if (!write_reg(REG_PWR_MGMT_1, 0x80)) return false;
    HAL_Delay(100);
    if (!write_reg(REG_PWR_MGMT_1, 0x01)) return false;
    HAL_Delay(10);

    /* 3. Low-pass filter ~44 Hz to smooth out motor vibration */
    if (!write_reg(REG_CONFIG, 0x03)) return false;

    /* 4. Ranges: gyro +/-500 deg/s, accel +/-4 g */
    if (!write_reg(REG_GYRO_CONFIG, 0x08)) return false;
    if (!write_reg(REG_ACCEL_CONFIG, 0x10)) return false;

    return true;
}

bool imu_read(imu_raw_t *out)
{
    /* Registers 0x3B..0x48 in a row: accel X,Y,Z, temperature, gyro X,Y,Z.
       Reading them in one transaction keeps all values from the same moment. */
    uint8_t buf[14];

    if (!read_regs(REG_ACCEL_XOUT_H, buf, sizeof(buf)))
        return false;

    out->ax = to_int16(&buf[0]);
    out->ay = to_int16(&buf[2]);
    out->az = to_int16(&buf[4]);
    /* buf[6], buf[7] = temperature, not needed */
    out->gx = to_int16(&buf[8]);
    out->gy = to_int16(&buf[10]);
    out->gz = to_int16(&buf[12]);

    return true;
}
