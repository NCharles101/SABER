/*
 * app.h
 *
 * Application code for the Saber balancing robot.
 * main.c only calls these two functions; everything we write lives in app.c.
 * I hope this is easier to read/grade :)
 */

#ifndef APP_H
#define APP_H

void app_init(void);          /* hardware setup, called before the RTOS starts */
void app_start_tasks(void);   /* creates queues + tasks, called before osKernelStart() */

#endif /* APP_H */
