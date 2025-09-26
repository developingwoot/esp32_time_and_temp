// display_manager.cpp - Implements TM1637 display operations

#include "display_manager.h"
#include <TM1637Display.h>
#include "config_manager.h"
#include <WiFi.h>

#define CLK_PIN  6  // Clock pin
#define DIO_PIN  5  // Data pin
#define BRIGHTNESS 2

TM1637Display display(CLK_PIN, DIO_PIN);

const uint8_t SEG_MINUS  = 0b01000000;  // '-'
// Character map for basic scrolling text (limited to 7-segment compatible letters)
const uint8_t charMap[128] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // 0-15
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // 16-31
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // 32-47
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111, // 9
    0, 0, 0, 0, 0, 0,                                     // 58-63
    0, // space
    0b01110111, // A
    0b01111100, // b
    0b00111001, // C
    0b01011110, // d
    0b01111001, // E
    0b01110001, // F
    0, // G (too hard to represent)
    0b01110110, // H
    0b00000110, // I
    0b00011110, // J
    0, // K
    0b00111000, // L
    0, // M
    0b01010100, // n
    0b01011100, // o
    0b01110011, // P
    0, // Q
    0b01010000, // r
    0b01101101, // S
    0b01111000, // t
    0b00111110, // U
    0, // V
    0, // W
    0, // X
    0b01101110, // Y
    0, // Z
};

void startDisplay() {
    Serial.println("Initializing TM1637 display...");
    Serial.print("CLK_PIN: ");
    Serial.println(CLK_PIN);
    Serial.print("DIO_PIN: ");
    Serial.println(DIO_PIN);
    
    display.setBrightness(BRIGHTNESS); // Max brightness
    
    // Test the display by showing all segments
    uint8_t allOn[] = {0xFF, 0xFF, 0xFF, 0xFF};
    display.setSegments(allOn);
    delay(1000);
    
    // Clear the display
    display.clear();
    Serial.println("Display initialized");
}

// void showMarquee(String displayText, int durationMs) {
//     // Convert to "scroll-friendly" format (no dots, just digits, space to indicate sections)
//     displayText.replace(".", " ");  // Replace dots with spaces for scrolling
//     displayText = "   " + displayText + "   ";  // Padding for clean entry/exit

//     int length = displayText.length();
//     unsigned long endTime = millis() + durationMs;

//     while (millis() < endTime) {
//         for (int i = 0; i < length - 3; i++) {
//             uint8_t segments[4];
            
//             for (int j = 0; j < 4; j++) {
//                 char c = displayText[i + j];
//                 if (c >= '0' && c <= '9') {
//                     segments[j] = display.encodeDigit(c - '0');
//                 } else if (c == ' ') {
//                     segments[j] = 0x00;  // Blank
//                 }
//             }
            
//             display.setSegments(segments);
//             delay(1000);  // Scroll speed - adjust to taste
            
//             if (millis() >= endTime) {
//                 return;
//             }
//         }
//     }

//     display.clear();
// }

void displayText(int position, String text) {
    
    // Clear display
    display.clear();
    
    // Create a scrolling substring
    String displayString = text;
    displayString += "    "; // Add spaces for scrolling effect
    
    // Calculate the index and show characters
    for (int i = 0; i < 4; i++) {
        if (position + i < displayString.length()) {
            char currentChar = displayString.charAt(position + i);
            display.showNumberDec(currentChar, false, 1, i);
        } else {
            display.showNumberDec(32, false, 1, i); // Display space character if out of bounds
        }
    }
}

uint8_t encodeChar(char c) {
    // Handle period specially for IP addresses
    if (c == '.') {
        return 0b10000000;  // Bottom dot segment
    }
    
    if (c == ':') {
        return 0b01000000;  // Middle dot segment (colon)
    }
    
    if (c >= 0 && c < 128) {
        return charMap[(uint8_t)c];
    }
    
    Serial.print("Unknown character: ");
    Serial.println(c);
    return 0;  // Unknown character = blank
}

void showMarquee(String text) {
    Serial.print("Displaying marquee text: '");
    Serial.print(text);
    Serial.println("'");
    
    // Replace any characters that might not display well
    text.replace(":", ".");
    
    String scrollText = "    " + text + "    ";  // Pad with spaces
    int textLen = scrollText.length();
    
    Serial.print("Scroll text length: ");
    Serial.println(textLen);

    for (int i = 0; i < textLen - 3; i++) {
        uint8_t segments[4] = { 
            encodeChar(scrollText[i]), 
            encodeChar(scrollText[i+1]), 
            encodeChar(scrollText[i+2]), 
            encodeChar(scrollText[i+3]) 
        };
        
        Serial.print("Displaying segment ");
        Serial.print(i);
        Serial.print(" of ");
        Serial.print(textLen - 4);
        Serial.print(": '");
        Serial.print(scrollText.substring(i, i+4));
        Serial.println("'");

        display.setSegments(segments);
        delay(500);  // Faster scroll speed
    }

    // Keep the last segment visible for a moment
    delay(1000);
    display.clear();
    Serial.println("Marquee display complete");
}

void displayTemperature(float temp) {
    int temperature = (int)temp;
    // 'C' is 0b00111001, 'F' is 0b01110001
    uint8_t unit_seg = useCelsius ? encodeChar('C') : encodeChar('F');

    uint8_t segments[4] = {0}; // Array to store digit segments

    if (temperature < 0) {
        // Negative temperature: Convert to positive for digit extraction
        int absTemp = abs(temperature);

        if (absTemp < 10){
            // Two-digit negative temperature (e.g., -8F)
            segments[0] = 0x00;  // Blank space
            segments[1] = SEG_MINUS;  // '-' sign
            segments[2] = display.encodeDigit(absTemp % 10); // Ones place
            segments[3] = unit_seg;
        }
        else if (absTemp < 100) {
            // Two-digit negative temperature (e.g., -25F)
            segments[0] = SEG_MINUS;  // '-' sign
            segments[1] = display.encodeDigit(absTemp / 10); // Tens place
            segments[2] = display.encodeDigit(absTemp % 10); // Ones place
            segments[3] = unit_seg;
        } else {
            // Three-digit negative temperature (e.g., -105F)
            segments[0] = SEG_MINUS;  // '-' sign
            segments[1] = display.encodeDigit(absTemp / 100); // Hundreds place
            segments[2] = display.encodeDigit((absTemp / 10) % 10); // Tens place
            segments[3] = display.encodeDigit(absTemp % 10); // Ones place (No 'F' due to space limit)
        }
    } else {
        // Positive temperature (same logic as before)
        if (temperature < 100) {
            // Two-digit positive temperature (e.g., 45 F)
            segments[0] = display.encodeDigit(temperature / 10);  // Tens place
            segments[1] = display.encodeDigit(temperature % 10);  // Ones place
            segments[2] = 0x00;  // Blank space
            segments[3] = unit_seg;
        } else {
            // Three-digit positive temperature (e.g., 102F)
            segments[0] = display.encodeDigit(temperature / 100);   // Hundreds place
            segments[1] = display.encodeDigit((temperature / 10) % 10); // Tens place
            segments[2] = display.encodeDigit(temperature % 10);    // Ones place
            segments[3] = unit_seg;
        }
    }

    display.setSegments(segments, 4); // Show the temperature
}

void displayTime(int hour, int minute, bool isPM) {
    if (hour > 12) hour -= 12;
    if (hour == 0) hour = 12;

    uint8_t colon = 0b01000000;  // Segment for colon in TM1637
    display.showNumberDecEx(hour * 100 + minute, colon, true);
}

void displayYear(int year) {
    display.showNumberDecEx(year, false);
}
