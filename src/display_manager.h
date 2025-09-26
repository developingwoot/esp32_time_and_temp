// display_manager.h - Handles TM1637 display operations

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>

void displayYear(int year);
void startDisplay();
void showMarquee(String displayText);
void displayTemperature(float temp);
void displayTime(int hour, int minute, bool isPM);
uint8_t encodeChar(char c);
void displayText(int position, String text);

#endif
