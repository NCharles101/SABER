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

#define PWM_PERIOD     4199    /* 84 MHz / (4199+1) = 20 kHz */

/* ---------------------------------------------------------------------------
 * CALIBRATION - set these per motor (see instructions in app.c MOTOR_TEST or I will cry when you ask me)

 Those instructions took forever to write

 *   *_MIN_PWM : lowest PWM that reliably starts that wheel from a standstill
 *   *_MAX_PWM : PWM at full effort. Lower the STRONGER motor's value until
 *               both wheels spin at the same top speed.
 *   *_INVERT  : 1 if that wheel spins backward when told to go forward
 * ------------------------------------------------------------------------- */
#define LEFT_MIN_PWM    2900
#define LEFT_MAX_PWM    4199
#define LEFT_INVERT     0

#define RIGHT_MIN_PWM   2800
#define RIGHT_MAX_PWM   4099
#define RIGHT_INVERT    0

extern TIM_HandleTypeDef htim3;   /* created by CubeMX in main.c. I swear it is not random*/

/* Converts effort (-1000..1000) to a signed PWM value for one motor.
   Any non-zero effort starts at that motor's minimum, so small commands still move it. */
static int32_t effort_to_pwm(int32_t effort, int32_t min_pwm, int32_t max_pwm)
{
    if (effort == 0)
        return 0;

    int32_t mag = (effort > 0) ? effort : -effort;
    if (mag > MOTOR_EFFORT_MAX)
        mag = MOTOR_EFFORT_MAX;

    int32_t pwm = min_pwm + (mag * (max_pwm - min_pwm)) / MOTOR_EFFORT_MAX;

    return (effort > 0) ? pwm : -pwm;
}

/* Drives one motor: ch_in1/ch_in2 are its two TIM3 channels */
static void drive(uint32_t ch_in1, uint32_t ch_in2, int32_t pwm)
{
    if (pwm >= 0)
    {
        __HAL_TIM_SET_COMPARE(&htim3, ch_in1, (uint32_t)pwm);
        __HAL_TIM_SET_COMPARE(&htim3, ch_in2, 0);
    }
    else
    {
        __HAL_TIM_SET_COMPARE(&htim3, ch_in1, 0);
        __HAL_TIM_SET_COMPARE(&htim3, ch_in2, (uint32_t)(-pwm));
    }
}

void motor_init(void)
{
    /* CubeMX sets the period to 65535 (1.3 kHz, audible whine "EEEEEEEERRRRRRRRREEEEEEEEEE").
       Overrode it here to 20 kHz so a code regeneration can't undo it. TAKE THAT*/
    __HAL_TIM_SET_AUTORELOAD(&htim3, PWM_PERIOD);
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

    drive(TIM_CHANNEL_1, TIM_CHANNEL_2, effort_to_pwm(left,  LEFT_MIN_PWM,  LEFT_MAX_PWM));
    drive(TIM_CHANNEL_3, TIM_CHANNEL_4, effort_to_pwm(right, RIGHT_MIN_PWM, RIGHT_MAX_PWM));
}

void motor_stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, 0);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_4, 0);
}
