# Arduino-ECG: A simple and tiny ECG system

![Arduino_ECG](Arduino_ECG.jpg)

This repository contains the source code and hardware description of a simple Arduino based ECG device. 

I built my first simple ECG system in the mid 1980s based on circuits described in the german electronics 
book "Herzklopfen sichtbar gemacht - Einfache medizinische Me&szlig;ger&auml;te selbstgebaut" by Georg Walz, 
published at Franzis in 1984:

![Walz book](walz.jpg)

Interestingly I could use that knowledge gained as a teenager when I went to university where I worked 
as a "HiWi" (research assistant) at the institute for psychology. Fortunately for me, they did pretty 
interesting work in psychophysiology and needed a lot of electronics, computer systems, and software
for "big data" processing. "Big" was big enough for me to trot from the psychology institute to the 
computer center carrying magnetic tapes for post-processing.

Things have become so much simpler nowadays. An ECG amplifier back then was an intricate circuit built
from discrete components. The first state was typically an instrumentation amplifier, sometimes with
an extra FET input stage. This was followed by a steep notch filter to get rid of the power grid 
noise (50 Hz here in Germany, 60 Hz in the USA). This was then followed by an isolation amplifier 
(this is missing from the design described in the following!) and an output stage. This whole system 
was battery powered to make sure there was no risk of electrocuting the test subject. The analog 
output signal was then fed to a VME bus ADC card. Data gathering was done with a Motorola 68020 
based computer system. This data was then copied (by tapes first, then by network - what a time saver
this was! :-) ) to other systems for more sophisticated processing steps. 

This project uses an [Arduino Mega2560](https://docs.arduino.cc/hardware/mega-2560/), 
an [ILI9486 3.5" TFT display](https://www.lcdwiki.com/3.5inch_Arduino_Display-UNO), and a 
[AD8232 ECG amplifier](https://www.sparkfun.com/sparkfun-single-lead-heart-rate-monitor-ad8232.html). As 
electrodes I use [Tiga-Med ECG Solid Gel Electrodes 45 mm Pack](https://www.amazon.de/dp/B005N6WIMY?ref=ppx_yo2ov_dt_b_fed_asin_title).

An important disclaimer before we continue: 

**I take no responsibility whatsoever for this device, its software, etc. This device should not be
run from any computer or power supply connected to mains while connected to a person! Build and 
use it at your own risk!**

# Hardware
Connecting the TFT display to the Arduino is easy since it is just a shield which can be plugged on
top of the Mega2560 board. The AD8232 board requires three or five dedicated connections (depending
on the use of the lead-off detection circuitry):

|AD8232 pin|Arduino pin|In/out|Description|
|----------|-----------|------|-----------|
|GND|GND|N/A|Ground connection|
|3V3|3V3|N/A|3.3V supply voltage|
|OUTPUT|A6|IN|Analog/digital converter input 6|
|LO-|D53|IN|Negative lead off (high)|
|LO+|D52|IN|Positive lead off (high)|
||D51|IN|Stop (low)|
||D49|IN|Test (low)|

The digital inputs D51 and D49 are optional. If D51 is tied low, the system halts. If D49 is tied 
low the system enters a test mode where it replays a single PQRST-curve over and over again. This
is mainly useful for debugging and demonstration purposes. However, the system will run fine without
these two pins connected. 

The beautiful enclosure was developed by my friend V. Martin. Here is 
a short description of the design process: [Geh&auml;use f&uuml;r den EKG-Aufbau](EKG140_Montage.pdf)
This [ZIP-file](Arduino_ECG_enclosure.zip) contains the STL-files for the enclosure.

![explosion picture](aufbau.png)

# Software
The system is pretty basic (and leaves much room for enhancements, most notably an "R" detection 
would be nice and could be the basis for a BPM display). The screen shows four graphic elements:

In the upper left and right corner are two coloured rectangles. Depending on the mode of operation they show different colors:
- In test mode both are blue (D51 low).
- When the system is stopped (D49 low) both are yellow.
- When the system is running and gathering data both are green. If any of the two chest electrodes gets disconnected the left or right (or both) rectangles is switched to red and data sampling is halted.

The [actual program](Arduino_ECG) is incredibly short:
```
/*
**
**  Simple one channel ECG system based on an Arduino MEGA2560.
**
**  Hardware requirements:
**
**    - Arduino Mega2560
**    - ILI9486 3.5" TFT display
**    - AD8232 ECG breakout board
**
**   In the top left and right corners of the display are two rectangles 
**  which display the current state of the system. If both are green, 
**  the leads are connected and data is gathered. If the system is halted
**  by means of the toggle switch, these two rectangles are yellow. If 
**  one of both leads are disconnected, the corresponding rectangle is 
**  red and data sampling is halted. If the system is running in test mode
**  the two rectangles are blue.
**
**  Todo:
**
**    - Determine BPM
**
**  B. Ulmann     20.12.2026  Initial version committed.
**                22.12.2026  Added leads off detection.
**                            Stop data gathering and display if STOP_PIN == GND.
**                            Added realistic test data.
**                            Test mode can be activated by tying TEST_PIN to GND.
**                23.12.2026  Fixed bug in state machine.
**
*/

#include <TimerThree.h>
#include <TouchScreen.h>
#include <LCDWIKI_GUI.h>
#include <LCDWIKI_KBV.h>

#ifndef TRUE
# define TRUE 1
# define FALSE !TRUE
#endif

#define STATE_RUNNING       0   // Simple state machine
#define STATE_DISCONNECTED  1
#define STATE_TEST          2
#define STATE_STOPPED       3

#define CHECK_INTERVAL      10  // Check interval for leads check in milliseconds

#define BLACK   0x0000          // TFT colors
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define CYAN    0x07FF
#define MAGENTA 0xF81F
#define YELLOW  0xFFE0
#define WHITE   0xFFFF

#define WIDTH   480           // Width of the TFT display
#define HEIGHT  320           // Height of the TFT display
#define LS_SIZE 30            // Size of lead state boxes (top left and right)

#define TFT_MODEL     ILI9486 // TFT model
#define TFT_ROTATION  3       // Rotation mode - USB jack is on the right
#define TFT_CS        A3      // TFT control lines
#define TFT_CD        A2
#define TFT_WR        A1
#define TFT_RD        A0
#define TFT_RESET     A4

// Inputs from the AD8232 board:
#define LO_PLUS       53      // Positive lead off (high)
#define LO_MINUS      52      // Negative lead off (high)
#define INPUT         A6      // Analog input channel

// Control inputs from toggle switch:
#define STOP_PIN      51      // Start/stop button
#define TEST_PIN      49      // If D49 == GND -> test mode.

#define SECONDS       3       // Seconds for one display width

#define BAUD_RATE 115200      // Serial line speed

// Instantiate a display object
LCDWIKI_KBV disp(TFT_MODEL, TFT_CS, TFT_CD, TFT_WR, TFT_RD, TFT_RESET);

int running   = TRUE;         // Pause data gathering and display if FALSE.
int test_mode = FALSE;        // Display test data if TRUE.

// Delay time in microseconds for the timer interrupt:
uint16_t delay_us = ((long) 1000000 / (long) WIDTH) * SECONDS;

#define TEST_LENGTH  230      // Length of the following test data array.
uint16_t test_data[] = {
  601, 595, 590, 589, 585, 580, 580, 581, 582, 583, 582, 579, 579, 578, 579, 
  580, 579, 578, 581, 584, 586, 585, 585, 590, 595, 594, 593, 599, 603, 605, 
  603, 600, 597, 598, 603, 606, 605, 601, 600, 602, 601, 596, 595, 598, 600, 
  601, 601, 600, 599, 599, 602, 602, 601, 600, 602, 606, 604, 599, 607, 616, 
  627, 632, 632, 631, 635, 641, 639, 633, 625, 621, 618, 618, 614, 608, 605, 
  599, 593, 595, 596, 596, 595, 595, 598, 600, 597, 595, 598, 600, 601, 601, 
  600, 596, 597, 601, 602, 624, 664, 716, 787, 870, 918, 907, 820, 637, 291, 
  349, 413, 474, 522, 562, 591, 609, 618, 624, 629, 632, 634, 637, 640, 646, 
  652, 654, 654, 655, 657, 658, 658, 658, 660, 664, 668, 669, 672, 676, 681, 
  686, 691, 696, 700, 702, 707, 721, 729, 734, 737, 742, 749, 753, 757, 763, 
  766, 766, 764, 763, 765, 764, 760, 750, 738, 726, 718, 710, 701, 688, 673, 
  657, 646, 637, 631, 624, 617, 610, 606, 603, 600, 598, 594, 591, 590, 588, 
  585, 581, 579, 584, 586, 583, 584, 586, 588, 590, 590, 592, 595, 596, 598, 
  598, 595, 593, 596, 599, 601, 599, 600, 599, 602, 604, 604, 604, 606, 607, 
  607, 604, 602, 601, 601, 605, 605, 604, 602, 602, 603, 602, 598, 595, 595, 
  597, 601, 604, 604, 602
};

void draw_second_markers() {  // Draw second markers.
  disp.Set_Draw_color(GREEN);

  for (uint16_t i = 1; i <= SECONDS; i++) {
    uint16_t x = WIDTH / SECONDS * i;
    disp.Draw_Line(x, 0, x, 50);
  }
}

void display_state(int left, int right) {       // Draw the two status rectangles.
  disp.Fill_Rect(0, 0, LS_SIZE - 1, LS_SIZE - 1,             left);
  disp.Fill_Rect(WIDTH - LS_SIZE, 0, WIDTH - 1, LS_SIZE - 1, right);    
}

void setup() {
  pinMode(LO_PLUS,  INPUT_PULLUP);              // Positive lead detect
  pinMode(LO_MINUS, INPUT_PULLUP);              // Negative lead detect
  pinMode(STOP_PIN, INPUT_PULLUP);              // Stop switch
  pinMode(TEST_PIN, INPUT_PULLUP);              // Test pin

  Serial.begin(BAUD_RATE);                      // Initialize serial line interface.

  disp.Init_LCD();                              // Initialize TFT display.
  disp.Set_Rotation(3);
  disp.Fill_Screen(BLACK);
  disp.Set_Draw_color(255, 255, 255);

  draw_second_markers();
  
  Timer3.initialize(delay_us);                  // This must be the last thing in setup()!
}

void sample_and_display() {
  static uint16_t yb_old[WIDTH],                // We need to remember the values of the 
                  yb[WIDTH],                    // previous plot in order to erase them.
                  y_old = -1,
                  x = 0, y;

  if (!running)                                 // Just return when the system has been stopped.
    return;

  if (test_mode) {                              // Yield test data.
    static uint16_t t = 0;
    y = 1023 - test_data[t++];                  // This data is heads up but must be upside down for later.
    if (t == TEST_LENGTH)                       // Wrap around.
      t = 0;
  } else {                                      // We are not in test mode -> read actual data.
    y = analogRead(INPUT);
  }

  Serial.print(String(1023 - y) + "\n");        // The data is upside down due to the display coordinates.

  y >>= 2;                                      // Scale and shift data for the display.
  y += 60;

  if(y_old != -1 && x) {                        // Draw a single line
    disp.Set_Draw_color(BLACK);                 // but erase the old line
    disp.Draw_Line(x - 1, yb_old[x], x, yb[x]); // at this position first.

    disp.Set_Draw_color(WHITE);
    disp.Draw_Line(x - 1, y_old, x, y);

    yb_old[x] = y_old;                           // Remember the new line's coordinates for future erasure.
    yb[x] = y;
  }

  y_old = y;

  x++;
  if (x == WIDTH)                                 // Wrap around the display.
    x = 0;
}

// The central loop just checks the leads, the run/stop toggle switch
// and the test pin regularly. Data gathering and plotting is done under 
// timer control in an interrupt routine.
void loop() { 
  static int state = STATE_DISCONNECTED;

  if (test_mode) {                                  // Test mode overrides everything
    if (state != STATE_TEST) {
      Timer3.detachInterrupt();                     // Stop sampling.
      display_state(BLUE, BLUE);                    // Display system state
      Timer3.attachInterrupt(sample_and_display);   // Start/continue sampling
      state = STATE_TEST;
    }
  } else {
    if (running) {
      int lo_plus  = digitalRead(LO_PLUS);          // Are the leads connected?
      int lo_minus = digitalRead(LO_MINUS);

      if (lo_plus || lo_minus) {                    // One or two leads are disconnected.
        Timer3.detachInterrupt();                   // Stop sampling.
        display_state(lo_plus  ? RED : GREEN,       // Display lead state.
                      lo_minus ? RED : GREEN); 
        state = STATE_DISCONNECTED;
      } else if (state != STATE_RUNNING) {
        Timer3.detachInterrupt();                   // Stop sampling.
        display_state(GREEN, GREEN);                // Display system state
        state = STATE_RUNNING;
        Timer3.attachInterrupt(sample_and_display); // Start/continue sampling
      }
    } else {                                        // We are stopped.
      Timer3.detachInterrupt();                     // Stop sampling.
      display_state(YELLOW, YELLOW);                // Display stopped state.
      state = STATE_STOPPED;
    }
  }

  running   =  digitalRead(STOP_PIN);               // Check if the switch has been set to STOP.
  test_mode = !digitalRead(TEST_PIN);               // Has test mode been activated?

  delay(CHECK_INTERVAL);
}
```
