// time_manager.h - Handles NTP time retrieval and conversion to local timezone

#ifndef TIME_MANAGER_H
#define TIME_MANAGER_H

#include <Arduino.h>

extern int currentHour;

void fetchTimezoneOffset();
void displayCurrentTime();
void initializeTime();

#endif
