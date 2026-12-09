/*
 * motor.h
 *
 * Two DC motors through a DRV8833, driven by TIM3 PWM:
 *   Left  motor: TIM3_CH1 (PA6) -> AIN1,  TIM3_CH2 (PA7) -> AIN2
 *   Right motor: TIM3_CH3 (PB0) -> BIN1,  TIM3_CH4 (PB1) -> BIN2
 */

#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

#define MOTOR_PWM_MAX   4199    /* full speed; 84 MHz / (4199+1) = 20 kHz PWM */

/* Sets 20 kHz PWM and starts all four channels at 0 (stopped). */
void motor_init(void);

/* Speeds from -MOTOR_PWM_MAX (full reverse) to +MOTOR_PWM_MAX (full forward).
   Values outside that range are clamped. */
void motor_set(int32_t left, int32_t right);

/* Both motors off (coast). */
void motor_stop(void);

#endif /* MOTOR_H */
