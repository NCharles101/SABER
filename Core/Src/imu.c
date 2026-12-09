/*
 * imu.c
 *
 * Minimal MPU6050 driver for the Saber balancing robot.
 * 
 * Trying to fix stuck IMU bug
 * 
 */

#include "main.h"
#include "imu.h"

/* I2C address: 0x68 when AD0 is low/unconnected. HAL wants it shifted left. */
#define IMU_ADDR          (0x68u << 1)
#define IMU_TIMEOUT_MS    10u
#define INIT_ATTEMPTS     3

/* The only MPU6050 registers this driver needs */
#define REG_CONFIG        0x1Au   /* digital low-pass filter      */
#define REG_GYRO_CONFIG   0x1Bu   /* gyro full-scale range        */
#define REG_ACCEL_CONFIG  0x1Cu   /* accel full-scale range       */
#define REG_ACCEL_XOUT_H  0x3Bu   /* first data register          */
#define REG_PWR_MGMT_1    0x6Bu   /* sleep / reset / clock source */
#define REG_WHO_AM_I      0x75u   /* should read 0x68             */

/* I2C1 pins (must match CubeMX) - used only for bus recovery */
#define SCL_PIN           GPIO_PIN_6
#define SDA_PIN           GPIO_PIN_7
#define I2C_PORT          GPIOB

extern I2C_HandleTypeDef hi2c1;

static uint8_t fail_step = 0;
static uint8_t last_id   = 0;

uint8_t imu_fail_step(void) { return fail_step; }
uint8_t imu_who_am_i(void)  { return last_id; }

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

/* Rough ~5 microsecond pause (only used during bus recovery) */
static void short_pause(void)
{
    for (volatile int i = 0; i < 100; i++) { }
}

/*
 * I2C bus recovery.
 * If the STM32 was reset in the middle of a read, the MPU6050 can be stuck
 * holding SDA low, waiting for clock pulses that never come. Pressing RESET
 * doesn't fix it because the MPU6050 isn't reset. This sends up to 9 clock
 * pulses by hand to let it finish, then a STOP, then restarts the I2C peripheral.
 */
static void bus_recover(void)
{
    GPIO_InitTypeDef g = {0};

    HAL_I2C_DeInit(&hi2c1);   /* release the pins from the I2C peripheral */

    __HAL_RCC_GPIOB_CLK_ENABLE();
    g.Pin   = SCL_PIN | SDA_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_OD;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(I2C_PORT, &g);
    HAL_GPIO_WritePin(I2C_PORT, SCL_PIN | SDA_PIN, GPIO_PIN_SET);
    short_pause();

    /* Clock out whatever the sensor is stuck sending */
    for (int i = 0; i < 9; i++)
    {
        HAL_GPIO_WritePin(I2C_PORT, SCL_PIN, GPIO_PIN_RESET);
        short_pause();
        HAL_GPIO_WritePin(I2C_PORT, SCL_PIN, GPIO_PIN_SET);
        short_pause();
    }

    /* STOP condition: SDA goes low -> high while SCL is high */
    HAL_GPIO_WritePin(I2C_PORT, SDA_PIN, GPIO_PIN_RESET);
    short_pause();
    HAL_GPIO_WritePin(I2C_PORT, SDA_PIN, GPIO_PIN_SET);
    short_pause();

    /* Hard-reset the I2C peripheral (clears a stuck BUSY flag), then re-init.
       HAL_I2C_Init() puts the pins back into I2C mode. */
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    HAL_I2C_Init(&hi2c1);
}

/* One attempt at setting up the sensor. Records which step failed. */
static bool try_init(void)
{
    /* 1. Is the sensor there? */
    last_id = 0;
    if (!read_regs(REG_WHO_AM_I, &last_id, 1)) { fail_step = 1; return false; }
    if (last_id != 0x68)                        { fail_step = 2; return false; }

    /* 2. Reset it, then wake it up using the gyro's clock (more stable) */
    if (!write_reg(REG_PWR_MGMT_1, 0x80))       { fail_step = 3; return false; }
    HAL_Delay(100);
    if (!write_reg(REG_PWR_MGMT_1, 0x01))       { fail_step = 3; return false; }
    HAL_Delay(10);

    /* 3. Low-pass filter ~44 Hz to smooth out motor vibration */
    if (!write_reg(REG_CONFIG, 0x03))           { fail_step = 4; return false; }

    /* 4. Ranges: gyro +/-500 deg/s, accel +/-4 g */
    if (!write_reg(REG_GYRO_CONFIG, 0x08))      { fail_step = 5; return false; }
    if (!write_reg(REG_ACCEL_CONFIG, 0x08))     { fail_step = 5; return false; }

    fail_step = 0;
    return true;
}

bool imu_init(void)
{
    for (int attempt = 0; attempt < INIT_ATTEMPTS; attempt++)
    {
        if (try_init())
            return true;

        /* A wrong WHO_AM_I means a different chip, not a stuck bus */
        if (fail_step == 2)
            return false;

        bus_recover();
        HAL_Delay(10);
    }
    return false;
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

//Will this fix the bug or did we break the robot when testing? Only time will tell