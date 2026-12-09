/*
 * app.c
 *
 * Saber balancing robot - FreeRTOS application
 * I did it like microprocessor class instead of embedded class. I am stupid
 *
 *   IMU task-->(angle queue)-->Control task-->motors
 *       |                              |
 *       ------(telemetry queue)---------->  Telemetry task-->UART (printf)
 *
 *   IMU task        : every 5 ms, reads the MPU6050 and computes the tilt angle
 *   Control task    : waits for each new angle, decides motor speeds
 *   Telemetry task  : low priority, the ONLY task that calls printf
 */

#include "main.h"
#include "cmsis_os.h"
#include "app.h"
#include "imu.h"
#include "tilt.h"
#include "motor.h"
#include <stdio.h>

/* ----------------------------- Settings ----------------------------------- YAY!*/
#define IMU_PERIOD_MS       5       /* 200 Hz */
#define TELEM_EVERY         20      /* send telemetry every 20 control cycles = 10 Hz */
#define FALL_ANGLE_DEG      45.0f   /* beyond this, the robot has fallen: motors off (we no like fall)*/
#define IMU_TIMEOUT_MS      50      /* no angle for this long = IMU problem: motors off */

/* 1 = spin each wheel in turn to check wiring/direction (WHEELS OFF THE GROUND!)
   0 = normal mode (motors stay off until PID is added) */
#define MOTOR_TEST          0
#define MOTOR_TEST_SPEED    1500    /* about 35% of full speed. . .I think. . .maybe */

/* ----------------------------- Messages ----------------------------------- */
typedef struct {
    float    angle;     /* degrees, 0 = upright */
    uint32_t tick;      /* when it was measured (ms) */
} angle_msg_t;

typedef struct {
    uint32_t tick;
    float    angle;
    int32_t  left;      /* motor commands that were applied */
    int32_t  right;
    uint8_t  fallen;    /* 1 if the safety cutoff is active */
} telem_msg_t;

/* ------------------------- Queues and tasks ------------------------------- */
/*This is the important thing I changed. Please be proud. Smile :)*/

static osMessageQueueId_t angle_queue;
static osMessageQueueId_t telem_queue;

static void imu_task(void *arg);
static void control_task(void *arg);
static void telem_task(void *arg);

static const osThreadAttr_t imu_attr     = { .name = "imu",     .stack_size = 1024, .priority = osPriorityAboveNormal };
static const osThreadAttr_t control_attr = { .name = "control", .stack_size = 1024, .priority = osPriorityHigh };
static const osThreadAttr_t telem_attr   = { .name = "telem",   .stack_size = 2048, .priority = osPriorityLow };

/* ---------------------------- printf -> UART ------------------------------- */
extern UART_HandleTypeDef huart2;

int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/* ============================== Startup!!!!!!!! =================================== */

void app_init(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("\r\n=== Saber boot (FreeRTOS) ===\r\n");

    motor_init();   /* motors off first, before anything else! Important */

    if (imu_init())
        printf("IMU init OK\r\n");
    else
        printf("IMU init FAILED\r\n");

    printf("Calibrating gyro, keep the robot still...\r\n");
    if (tilt_init())
        printf("Calibration done\r\n");
    else
        printf("Calibration FAILED\r\n");
}

void app_start_tasks(void)
{
    angle_queue = osMessageQueueNew(4, sizeof(angle_msg_t), NULL);
    telem_queue = osMessageQueueNew(8, sizeof(telem_msg_t), NULL);

    osThreadNew(imu_task,     NULL, &imu_attr);
    osThreadNew(control_task, NULL, &control_attr);
    osThreadNew(telem_task,   NULL, &telem_attr);
}

/* ============================== IMU task ================================== */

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
        msg.angle = tilt_update(&r, IMU_PERIOD_MS / 1000.0f);
        msg.tick  = osKernelGetTickCount();

        /* Timeout 0: never wait. If the queue is full, this reading is dropped. */
        osMessageQueuePut(angle_queue, &msg, 0, 0);
    }
}

/* ============================ Control task ================================ */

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

static void control_task(void *arg)
{
    (void)arg;
    uint32_t count = 0;

    for (;;)
    {
        angle_msg_t in;
        int32_t left = 0, right = 0;
        uint8_t fallen = 0;

        /* Wait for the next angle. If none arrives in time, stop the motors. */
        if (osMessageQueueGet(angle_queue, &in, NULL, IMU_TIMEOUT_MS) != osOK)
        {
            motor_stop();
            continue;
        }

#if MOTOR_TEST
        motor_test_pattern(in.tick, &left, &right);
#else
        if (in.angle > FALL_ANGLE_DEG || in.angle < -FALL_ANGLE_DEG)
        {
            fallen = 1;     /* robot is lying down: keep motors off */
        }
        else
        {
            /* PID goes here in the next step I am figuring it out. 
            Pause! For now, motors stay off. */
            // I am testing slow. Please don't hurt me. My brain hurts

            left  = 0;
            right = 0;
        }
#endif

        motor_set(left, right);

        /* Send a status report to the telemetry task every TELEM_EVERY cycles */
        if (++count >= TELEM_EVERY)
        {
            count = 0;
            telem_msg_t t = { in.tick, in.angle, left, right, fallen };
            osMessageQueuePut(telem_queue, &t, 0, 0);   /* drop if full, never wait */
        }
    }
}

/* =========================== Telemetry task =============================== */

static void telem_task(void *arg)
{
    (void)arg;

    for (;;)
    {
        telem_msg_t t;
        if (osMessageQueueGet(telem_queue, &t, NULL, osWaitForever) != osOK)
            continue;

        /* Angle printed in tenths of a degree (52 = 5.2 deg) */
        printf("t=%lu  angle=%5d  L=%5ld  R=%5ld%s\r\n",
               (unsigned long)t.tick,
               (int)(t.angle * 10.0f),
               (long)t.left, (long)t.right,
               t.fallen ? "  [FALLEN - motors off]" : "");
    }
}
