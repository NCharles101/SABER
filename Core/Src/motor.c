/*
 * motor.c
 *
 * DRV8833 control: each motor has two inputs (IN1, IN2).
 *   Forward : IN1 = PWM, IN2 = 0
 *   Reverse : IN1 = 0,   IN2 = PWM
 *   Stop    : both 0 (coast)
 */

#include "main.h"
#include "motor.h"

/* If a wheel spins the wrong way, flip its setting here (0 or 1).
   On most robots one motor is mounted mirrored, so one of these ends up 1. */
#define LEFT_INVERT    0
#define RIGHT_INVERT   0

extern TIM_HandleTypeDef htim3;   /* created by CubeMX in main.c. I swear it is not random*/

static int32_t clamp(int32_t v)
{
    if (v >  MOTOR_PWM_MAX) return  MOTOR_PWM_MAX;
    if (v < -MOTOR_PWM_MAX) return -MOTOR_PWM_MAX;
    return v;
}

/* Drives one motor: ch_in1/ch_in2 are its two TIM3 channels */
static void drive(uint32_t ch_in1, uint32_t ch_in2, int32_t speed)
{
    speed = clamp(speed);

    if (speed >= 0)
    {
        __HAL_TIM_SET_COMPARE(&htim3, ch_in1, (uint32_t)speed);
        __HAL_TIM_SET_COMPARE(&htim3, ch_in2, 0);
    }
    else
    {
        __HAL_TIM_SET_COMPARE(&htim3, ch_in1, 0);
        __HAL_TIM_SET_COMPARE(&htim3, ch_in2, (uint32_t)(-speed));
    }
}

void motor_init(void)
{
    /* CubeMX sets the period to 65535 (1.3 kHz, audible whine).
       Override it here to 4199 (20 kHz) so a code regeneration can't undo it. */
    __HAL_TIM_SET_AUTORELOAD(&htim3, MOTOR_PWM_MAX);
    htim3.Instance->CR1 |= TIM_CR1_ARPE;   /* apply period changes cleanly */
    htim3.Instance->EGR  = TIM_EGR_UG;     /* load the new period now */

    motor_stop();

    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4);
}

void motor_set(int32_t left, int32_t right)
{
    if (LEFT_INVERT)  left  = -left;
    if (RIGHT_INVERT) right = -right;

    drive(TIM_CHANNEL_1, TIM_CHANNEL_2, left);
    drive(TIM_CHANNEL_3, TIM_CHANNEL_4, right);
}

void motor_stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_4, 0);
}
