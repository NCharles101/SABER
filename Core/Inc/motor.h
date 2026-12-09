/*
 * motor.h
 *
 * Two DC motors through a DRV8833, driven by TIM3 PWM:
 *   Left  motor: TIM3_CH1 (PA6) -> AIN1,  TIM3_CH2 (PA7) -> AIN2
 *   Right motor: TIM3_CH3 (PB0) -> BIN1,  TIM3_CH4 (PB1) -> BIN2
 * 
 * The rest of the code uses "effort" from -1000 to +1000. (Totally not a deadpool reference)
 * motor.c converts effort to PWM separately for each motor, so the same
 * effort gives the same real wheel speed even if the motors are mismatched.
 */

#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

#define MOTOR_EFFORT_MAX   1000

/* Sets 20 kHz PWM and starts all four channels at 0 (stopped). */
void motor_init(void);

/* Effort from -1000 (full reverse) to +1000 (full forward). 0 = stop.
   Values outside the range are clamped. */
void motor_set(int32_t left, int32_t right);

/* Both motors off (coast). */
void motor_stop(void);

#endif /* MOTOR_H */