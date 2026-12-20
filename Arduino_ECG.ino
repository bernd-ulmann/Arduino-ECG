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
**  Todo:
**
**    - Check for Leads-Off
**    - Determine BPM
**
**  B. Ulmann     20.12.2026  Initial version
**
*/

#include <TimerThree.h>

#include <LCDWIKI_GUI.h>
#include <LCDWIKI_KBV.h>

#define BLACK   0x0000        // TFT colors
#define BLUE    0x001F
#define RED     0xF800
#define GREEN   0x07E0
#define CYAN    0x07FF
#define MAGENTA 0xF81F
#define YELLOW  0xFFE0
#define WHITE   0xFFFF

#define WIDTH   480           // Width of the TFT display
#define HEIGHT  320           // Height of the TFT display

#define TFT_MODEL     ILI9486 // TFT model
#define TFT_ROTATION  3       // Rotation mode - USB jack is on the right
#define TFT_CS        A3      // TFT control lines
#define TFT_CD        A2
#define TFT_WR        A1
#define TFT_RD        A0
#define TFT_RESET     A4

#define LO_PLUS       53      // Positive lead off (high)
#define LO_MINUS      52      // Negative lead off (high)
#define INPUT         A6      // Analog input channel

#define SECONDS       5       // Seconds for one display width

#define BAUD_RATE 115200      // Serial line speed

LCDWIKI_KBV disp(TFT_MODEL,   // Instantiate a display object
                 TFT_CS,
                 TFT_CD,
                 TFT_WR,
                 TFT_RD,
                 TFT_RESET);

uint16_t xb_old[WIDTH],       // We need to remember what we drew
         yb_old[WIDTH],       // on the TFT in order to erase it 
         xb[WIDTH],           // successively
         yb[WIDTH], 
         x_old = -1, 
         y_old = -1;

// Delay time in microseconds for the timer interrupt:
uint16_t delay_us = ((long) 1000000 / (long) WIDTH) * SECONDS;

void setup() {
  pinMode(LO_PLUS,  INPUT);
  pinMode(LO_MINUS, INPUT);

  Serial.begin(BAUD_RATE);

  disp.Init_LCD();
  disp.Set_Rotation(3);
  disp.Fill_Screen(BLACK);
  disp.Set_Draw_color(255, 255, 255);

  draw_grid();

  Timer3.initialize(delay_us);
  Timer3.attachInterrupt(sample_and_display);
}

void draw_grid() {
  disp.Set_Draw_color(GREEN);

  for (uint16_t i = 1; i <= SECONDS; i++) {  // Draw seconds grid
    uint16_t x = WIDTH / SECONDS * i;
    disp.Draw_Line(x, 0, x, 50);
  }
}

void sample_and_display() {
  static uint16_t x = 0;

  uint16_t y = analogRead(INPUT);

  Serial.print(String(y) + "\n");

  y >>= 2;
  y += 80;
  if(x_old != -1 && x) {
    disp.Set_Draw_color(BLACK);
    disp.Draw_Line(xb_old[x], yb_old[x], xb[x], yb[x]);

    disp.Set_Draw_color(WHITE);
    disp.Draw_Line(x_old, y_old, x, y);

    xb_old[x] = x_old;
    yb_old[x] = y_old;
    xb[x] = x;
    yb[x] = y;
  }

  x_old = x;
  y_old = y;

  x++;
  if (x == WIDTH)
    x = 0;
}

void loop() { // We just do nothing here, everything is timer controlled.
}
