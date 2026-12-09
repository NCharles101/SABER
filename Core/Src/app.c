/*
 * app.c
 *
 * Saber balancing robot - FreeRTOS application.
 *
 *   IMU task ---->(angle queue)-->  Control task-----> motors
 *       |                                |
 *       ------->(telemetry queue)---------->  Telemetry task----> UART (printf)
 *
 *   IMU task        : every 5 ms, reads the MPU6050 and computes the tilt angle
 *   Control task    : waits for each new angle, runs PID, drives the motors
 *   Telemetry task  : low priority, the ONLY task that calls printf
 */

#include "main.h"
#include "cmsis_os.h"
#include "app.h"
#include "imu.h"
#include "tilt.h"
#include "motor.h"
#include <stdio.h>

/* ----------------------------- Settings -----------------------------------YAYAYAYAY! */
#define IMU_PERIOD_MS       5       /* 200 Hz */
#define DT                  (IMU_PERIOD_MS / 1000.0f) //Free me from my misery
#define TELEM_EVERY         20      /* telemetry every 20 control cycles = 10 Hz */
#define IMU_TIMEOUT_MS      50      /* no angle for this long = IMU problem: motors off */

#define ERROR_DEADZONE      0.5f    /* degrees: smaller errors than this = no correction */

#define FALL_ANGLE_DEG      45.0f   /* past this, the robot has fallen: motors off */
#define ARM_ANGLE_DEG       5.0f    /* must be held this close to upright to (re)start */

#define BALANCE_SIGN        1.0f    /* flip to -1.0f if the wheels drive AWAY from the lean */
#define INTEGRAL_LIMIT      500.0f  /* caps the I term so it can't wind up */

/* 1 = spin each wheel in turn to check wiring/calibration (WHEELS OFF THE GROUND!)
   0 = normal balancing mode
   MOTOR_TEST_SPEED is effort (1..1000):
     1    -> each wheel runs at its *_MIN_PWM  (use to calibrate minimums)
     1000 -> each wheel runs at its *_MAX_PWM  (use to match top speeds) */
#define MOTOR_TEST          0
#define MOTOR_TEST_SPEED    1000

/* ------------------------------- Tuning ----------------------------------
 * Change one value at a time, rebuild, run, and watch how it behaves. I am cooked
 * ------------------------------------------------------------------------- */
#define KP          30.0f   /* effort per degree of tilt (effort range is +/-1000) */
#define KI          0.0f    /* effort per (degree * second) */
#define KD          0.0f    /* effort per (degree / second) */
#define SETPOINT    2.5f    /* angle where the robot actually balances */

/* ----------------------------- Messages ----------------------------------- */
typedef struct {
    float    angle;     /* degrees, 0 = upright */
    uint32_t tick;      /* when it was measured (ms) */
} angle_msg_t;
// MY EYESSSSSS!!! THEY BURNNNNNNNNNN

typedef struct {
    uint32_t tick;
    float    angle;
    int32_t  left;      /* motor effort that was applied (-1000..1000) */
    int32_t  right;
    uint8_t  armed;     /* 1 = balancing, 0 = motors off */
} telem_msg_t;

/* ------------------------- Queues and tasks ------------------------------- */
static osMessageQueueId_t angle_queue;
static osMessageQueueId_t telem_queue;

static void imu_task(void *arg);
static void control_task(void *arg);
static void telem_task(void *arg);

static const osThreadAttr_t imu_attr     = { .name = "imu",     .stack_size = 1024, .priority = osPriorityAboveNormal };
static const osThreadAttr_t control_attr = { .name = "control", .stack_size = 1024, .priority = osPriorityHigh };
static const osThreadAttr_t telem_attr   = { .name = "telem",   .stack_size = 2048, .priority = osPriorityLow };

/* ---------------------------- printf-> UART ------------------------------- */
extern UART_HandleTypeDef huart2;

int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/* ========================== Startup(It will break. Sorry) ============================== */

void app_init(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("\r\n=== Saber boot (FreeRTOS) ===\r\n");

    motor_init();   /* motors off first, before anything else */

    if (imu_init())
        printf("IMU init OK\r\n");
    else
        printf("IMU init FAILED at step %u (WHO_AM_I=0x%02X)\r\n",
            imu_fail_step(), imu_who_am_i());

    printf("Calibrating gyro, keep the robot still...\r\n");
    if (tilt_init())
        printf("Calibration done\r\n");
    else
        printf("Calibration FAILED\r\n");

    printf("Hold the robot upright to start balancing.\r\n");
}

void app_start_tasks(void)
{
    angle_queue = osMessageQueueNew(4, sizeof(angle_msg_t), NULL);
    telem_queue = osMessageQueueNew(8, sizeof(telem_msg_t), NULL);

    osThreadNew(imu_task,     NULL, &imu_attr);
    osThreadNew(control_task, NULL, &control_attr);
    osThreadNew(telem_task,   NULL, &telem_attr);
}

/* ============== IMU task (So you think hehehe. I need a day job)======= */

static void imu_task(void *arg)
{
    (void)arg;
    uint32_t next_wake = osKernelGetTickCount();

    for (;;)
    {
        /* Sleep until exactly the next 5 ms mark (no drift, unlike osDelay) */
        next_wake += IMU_PERIOD_MS;
        osDelayUntil(next_wake);

        imu_raw_t r;
        if (!imu_read(&r))
            continue;   /* skip this cycle; Control's timeout will catch a dead IMU */

        angle_msg_t msg;
        msg.angle = tilt_update(&r, DT);
        msg.tick  = osKernelGetTickCount();

        /* Timeout 0: never wait. If the queue is full, this reading is dropped. */
        osMessageQueuePut(angle_queue, &msg, 0, 0);
    }
}

/* ============== Control task (Why am I like thisssss???)================= */

#if MOTOR_TEST
/* Cycles: left fwd, left rev, right fwd, right rev, pause (1.5 s each) */
static void motor_test_pattern(uint32_t ms, int32_t *left, int32_t *right)
{
    *left = 0;
    *right = 0;
    switch ((ms / 1500) % 5)
    {
        case 0: *left  =  MOTOR_TEST_SPEED; break;
        case 1: *left  = -MOTOR_TEST_SPEED; break;
        case 2: *right =  MOTOR_TEST_SPEED; break;
        case 3: *right = -MOTOR_TEST_SPEED; break;
        default: break;
    }
}
#endif

/* Rounds the PID output and limits it to the motor effort range */
static int32_t to_effort(float out)
{
    if (out >  MOTOR_EFFORT_MAX) out =  MOTOR_EFFORT_MAX;
    if (out < -MOTOR_EFFORT_MAX) out = -MOTOR_EFFORT_MAX;
    return (int32_t)out;
}

static void control_task(void *arg)
{
    (void)arg;
    uint32_t count = 0;

    uint8_t armed = 0;          /* motors only run while armed */
    float   integral = 0.0f;
    float   prev_error = 0.0f;

    for (;;)
    {
        angle_msg_t in;
        int32_t left = 0, right = 0;

        /* Wait for the next angle. If none arrives in time, stop the motors. */
        if (osMessageQueueGet(angle_queue, &in, NULL, IMU_TIMEOUT_MS) != osOK)
        {
            motor_stop();
            armed = 0;
            continue;
        }

#if MOTOR_TEST
        motor_test_pattern(in.tick, &left, &right);
        armed = 1;
#else
        float error = in.angle - SETPOINT;

        /* --- Arming: start only when held near upright, stop when fallen --- */
        if (!armed && error > -ARM_ANGLE_DEG && error < ARM_ANGLE_DEG)
        {
            armed = 1;
            integral = 0.0f;
            prev_error = error;
        }
        if (error > FALL_ANGLE_DEG || error < -FALL_ANGLE_DEG)
        {
            armed = 0;
        } // So, how is the weather?

        /* --- PID --- */
        if (armed)
        {
            integral += error * DT;
            if (integral >  INTEGRAL_LIMIT) integral =  INTEGRAL_LIMIT;
            if (integral < -INTEGRAL_LIMIT) integral = -INTEGRAL_LIMIT;

            float derivative = (error - prev_error) / DT;
            prev_error = error;

            float out = KP * error + KI * integral + KD * derivative;
            out *= BALANCE_SIGN;

            if (error > -ERROR_DEADZONE && error < ERROR_DEADZONE){
                out = 0.0f;     /* close enough to balanced: don't twitch */
        }

            left = right = to_effort(out);
        }
#endif

        motor_set(left, right);

        /* Send a status report to the telemetry task every TELEM_EVERY cycles */
        if (++count >= TELEM_EVERY)
        {
            count = 0;
            telem_msg_t t = { in.tick, in.angle, left, right, armed };
            osMessageQueuePut(telem_queue, &t, 0, 0);   /* drop if full, never wait */
        }
    }
}

/* ======================= Telemetry task (I am hungry)============== */

static void telem_task(void *arg)
{
    (void)arg;

    for (;;)
    {
        telem_msg_t t;
        if (osMessageQueueGet(telem_queue, &t, NULL, osWaitForever) != osOK)
            continue;

        /* Angle printed in tenths of a degree (52 = 5.2 deg) */
        printf("t=%lu  angle=%5d  L=%5ld  R=%5ld  %s\r\n",
               (unsigned long)t.tick,
               (int)(t.angle * 10.0f),
               (long)t.left, (long)t.right,
               t.armed ? "BALANCING" : "off");
    }
}