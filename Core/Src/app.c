/*
 * app.c
 *
 * Application code for the Saber balancing robot.
 * I am very smart. . . Trust (I am so lost)
 */

#include "main.h"
#include "app.h"
#include "imu.h"
#include <stdio.h>

extern UART_HandleTypeDef huart2;   /* created by CubeMX in main.c */

/* Sends printf output out USART2 (the Nucleo's USB cable) */
int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

void app_init(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);   /* print each character right away */

    printf("\r\n=== Saber boot ===\r\n");

    if (imu_init())
        printf("IMU init OK\r\n");
    else
        printf("IMU init FAILED\r\n");
}

void app_loop(void)
{
    imu_raw_t r;

    if (imu_read(&r))
    {
        /* accel in milli-g (1000 = 1 g), gyro in tenths of deg/s (100 = 10.0 deg/s) */
        printf("A[mg] %5d %5d %5d | G[0.1dps] %5d %5d %5d\r\n",
               r.ax * 1000 / 8192, r.ay * 1000 / 8192, r.az * 1000 / 8192,
               r.gx * 100 / 655,   r.gy * 100 / 655,   r.gz * 100 / 655);
    }
    else
    {
        printf("Read failed\r\n");
    }

    HAL_Delay(200);
}
