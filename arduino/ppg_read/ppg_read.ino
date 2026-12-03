#include <Wire.h>
#include "MAX30105.h"

MAX30105 sensor;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin();
  if (!sensor.begin(Wire, I2C_SPEED_FAST)) {
    while (true) {
      Serial.println("max30101 not found, check wiring");
      delay(1000);
    }
  }

  // higher brightness bc ppg on wrist vs finger is smaller
  byte ledBrightness = 0x7F;
  // no averaging, keeps the output at exactly 50 hz
  byte sampleAverage = 1;
  // 3 = red + ir + green
  byte ledMode = 3;
  // samples per second
  int sampleRate = 50;
  // longest pulse = most sensitive
  int pulseWidth = 411;
  int adcRange = 4096;

  sensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);

  sensor.setPulseAmplitudeRed(0);
  sensor.setPulseAmplitudeIR(0);
}

void loop() {
  static int n = 0;
  sensor.check();

  while (sensor.available()) {
    if (n++ % 5 == 0) {
      // print every 5 samples bc the serial plotter only shows 50 points
      Serial.print("green:");
      Serial.println(sensor.getFIFOGreen());
    }

    sensor.nextSample();
  }
}
