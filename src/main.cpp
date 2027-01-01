#include <Arduino.h>
#include "Adafruit_seesaw.h"
#include <seesaw_neopixel.h>

#define DEFAULT_I2C_ADDR 0x30
#define NEOPIXELOUT 14

Adafruit_seesaw seesaw;
seesaw_NeoPixel pixels = seesaw_NeoPixel(4, NEOPIXELOUT, NEO_GRB + NEO_KHZ800);

void setup()
{
  Serial.begin(115200);

  // while (!Serial) delay(10);   // wait until serial port is opened

  Serial.println(F("Adafruit PID 5295 I2C QT Slide Potentiometer test!"));

  if (!seesaw.begin(DEFAULT_I2C_ADDR))
  {
    Serial.println(F("seesaw not found!"));
    while (1)
      delay(10);
  }

  uint16_t pid;
  uint8_t year, mon, day;

  seesaw.getProdDatecode(&pid, &year, &mon, &day);
  Serial.print("seesaw found PID: ");
  Serial.print(pid);
  Serial.print(" datecode: ");
  Serial.print(2000 + year);
  Serial.print("/");
  Serial.print(mon);
  Serial.print("/");
  Serial.println(day);

  if (pid != 5295)
  {
    Serial.println(F("Wrong seesaw PID"));
    while (1)
      delay(10);
  }

  if (!pixels.begin(DEFAULT_I2C_ADDR))
  {
    Serial.println("seesaw pixels not found!");
    while (1)
      delay(10);
  }

  Serial.println(F("seesaw started OK!"));

  pixels.setBrightness(255); // half bright
  pixels.show();             // Initialize all pixels to 'off'
}

void loop()
{

  for (uint8_t i = 0; i < pixels.numPixels(); i++)
  {
    pixels.setPixelColor(i, seesaw_NeoPixel::Color(random(0, 255), random(0, 255), random(0, 255)));
  }
  pixels.show();

  delay(50);
}