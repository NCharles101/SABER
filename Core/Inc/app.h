/*
 * app.h
 *
 * Application code for the Saber balancing robot.
 * main.c only calls these two functions; everything we write lives in app.c.
 * I hope this is easier to read/grade :)
 */

#ifndef APP_H
#define APP_H

void app_init(void);   /* runs once at startup */
void app_loop(void);   /* runs over and over inside while(1) */

#endif /* APP_H */
