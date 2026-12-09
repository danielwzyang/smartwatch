#include <Wire.h>
#include <math.h>
#include "MAX30105.h"
#include <Adafruit_LSM6DSOX.h>
#include "heartrate.h"
#include "sleep.h"
#include "sleep_quality.h"
#include "logs.h"
#include "time_sync.h"

MAX30105 ppg_sensor;
Adafruit_LSM6DSOX accel_sensor;

// the wrist angle is averaged and saved every 5 seconds
const int ANGLE_SECONDS = 5;

// one day of data, read back from the csv files when sleep runs
// global so it doesn't live on the stack
// day_hr has one number per minute of the day: that minute's average bpm (NAN = no reading)
// day_angle has one number per 5 seconds of the day: the average wrist angle over those 5 seconds (NAN = no reading)
float day_hr[sleep_detection::MAX_MINUTES];
float day_angle[sleep_detection::MAX_EPOCHS];

// prints the error every second forever so the watch stops here
void fail(const char *msg) {
  while (true) {
    Serial.println(msg);
    delay(1000);
  }
}

// works out last night's sleep from the csv files
// a day runs 3 pm to 3 pm so the whole night is inside one day
void run_sleep() {
  // the day to check is the 24 hours before the most recent 3 pm
  long end = time_sync::lastDayEnd(); // most recent 3 pm (today's, or yesterday's if it's not 3 pm yet)
  long start = end - 24 * 3600L; // 3 pm the day before

  // step 1: read that day out of the csv files into day_hr and day_angle
  Serial.println("loading logs...");
  logs::loadDay(
    logs::HR_PATH, // read /hr.csv
    day_hr, // into day_hr
    sleep_detection::MAX_MINUTES, // day_hr holds 1440 numbers, one per minute
    start, // only lines from this time
    60 // until 60 * 1440 seconds later (one line = 60 seconds)
  );
  logs::loadDay(
    logs::ANGLE_PATH, // read /angle.csv
    day_angle, // into day_angle
    sleep_detection::MAX_EPOCHS, // day_angle holds 17280 numbers, one per 5 seconds
    start, // only lines from this time
    ANGLE_SECONDS // until 5 * 17280 seconds later (one line = 5 seconds)
  );

  // a minute with 0 bpm had no heart rate reading
  for (int i = 0; i < sleep_detection::MAX_MINUTES; i++)
    if (day_hr[i] == 0) day_hr[i] = NAN;

  // step 2: find when they fell asleep and woke up (low, steady heart rate)
  // and the periods inside that where the wrist stayed still for 5+ minutes
  sleep_detection::Result r = sleep_detection::detectSleep(
    day_hr,
    sleep_detection::MAX_MINUTES, // how many numbers are in day_hr
    start + 60, // time at the end of day_hr's first minute
    day_angle,
    sleep_detection::MAX_EPOCHS, // how many numbers are in day_angle
    start + ANGLE_SECONDS // time at the end of day_angle's first 5 seconds
  );

  // step 3: score the sleep
  // hours actually asleep, how many times they moved, and % of the night spent asleep
  sleep_quality::Result q = sleep_quality::getQuality(r);

  // step 4: save the result to /sleep.csv and print it
  // prints "day: 3:00 pm to 3:00 pm"
  time_sync::printRange("day", start, end);

  // adds one line to /sleep.csv (empty if there was no answer)
  logs::addSleep(end, r, q);

  // not enough data, or no sleep found
  if (!r.valid || !q.valid) {
    Serial.println("no answer");
    return;
  }

  // prints "sleep: 9:59 pm to 6:06 am"
  time_sync::printRange("sleep", r.sleep_start, r.sleep_end);
  Serial.printf("asleep: %.1f hours of %.1f (%.1f%%)\n", q.sleep_minutes / 60, q.window_minutes / 60, q.sleep_percentage);
  Serial.printf("interruptions: %d, %.0f minutes\n", q.interruptions, q.interruption_minutes);
}

void setup() {
  Serial.begin(115200);

  // xiao esp32c3: sda = d4 (gpio 6), scl = d5 (gpio 7)
  // set them by hand so a generic board setting doesn't pick the wrong pins
  Wire.begin(6, 7);

  if (!ppg_sensor.begin()) fail("ppg sensor not found");

  ppg_sensor.setup(
    hr::BRIGHTNESS, // led brightness
    1, // no averaging, keep every sample
    3, // turn on the red, infrared and green leds
    hr::RATE, // 50 samples per second
    411, // led pulse width in microseconds (longest)
    4096 // reading range (smallest, most precise)
  );

  // only green is used for heart rate so turn red and infrared off
  ppg_sensor.setPulseAmplitudeRed(0);
  ppg_sensor.setPulseAmplitudeIR(0);

  if (!accel_sensor.begin_I2C()) fail("accelerometer not found");

  accel_sensor.setAccelRange(LSM6DS_ACCEL_RANGE_2_G); // +/- 2g
  accel_sensor.setAccelDataRate(LSM6DS_RATE_104_HZ);

  // start the file system and make any missing csv files
  if (!logs::begin()) fail("littlefs failed");

  // log times need the real clock
  // connects to wifi, gets the time from the internet, then turns wifi off
  if (!time_sync::sync()) fail("time sync failed");
}

void loop() {
  // static so they keep their values between loops
  // samples = sensor readings since startup, 50 a second, used to tell when a second / 5 seconds / minute has passed
  static unsigned long samples = 0;

  // running totals for this minute's average bpm
  // valid_seconds = seconds this minute where the heart rate algorithm gave an answer
  static float bpm_sum = 0;
  static int valid_seconds = 0;

  // running totals for this 5 seconds' average wrist angle
  static float angle_sum = 0;
  static int angle_count = 0;

  // live = print heart rate and angle every second for tools/plot_live.py
  // latest_angle = angle from the newest sample, the one live mode prints
  static bool live = false;
  static float latest_angle = 0;

  // serial commands: d = dump the logs, c = clear them, s = run sleep on the last full day
  // l = start live mode, q = stop it
  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'd') logs::dumpAll(); // print all 3 csv files
    else if (cmd == 'c') logs::clearAll(); // delete everything but the column names
    else if (cmd == 's') run_sleep(); // work out last night's sleep
    else if (cmd == 'x') Serial.println("watch running."); // check that it's alive
    else if (cmd == 'l') live = true; // start printing live data
    else if (cmd == 'q') live = false; // stop printing live data
  }

  // the heart rate sensor collects readings on its own, 50 a second
  // check() pulls in the new ones, then each one is handled below
  ppg_sensor.check();
  while (ppg_sensor.available()) {
    // green light reflected off the skin, it changes with each heartbeat
    float green = ppg_sensor.getFIFOGreen();
    ppg_sensor.nextSample();

    // read the accelerometer at the same time, converted from m/s^2 to g
    sensors_event_t a, g, t;
    accel_sensor.getEvent(&a, &g, &t);
    float x = a.acceleration.x / SENSORS_GRAVITY_STANDARD;
    float y = a.acceleration.y / SENSORS_GRAVITY_STANDARD;
    float z = a.acceleration.z / SENSORS_GRAVITY_STANDARD;

    // give both to the heart rate algorithm
    // it uses the acceleration to ignore heartbeats measured while the arm was moving
    hr::addSample(green, x, y, z);
    samples++;

    // wrist angle in degrees: how far z tilts up or down from the x-y plane
    latest_angle = atan2f(z, sqrtf(x * x + y * y)) * 180 / M_PI;
    angle_sum += latest_angle;
    angle_count++;

    // once a second: run the heart rate algorithm
    if (samples % hr::RATE == 0) {
      // bpm from the last 10 seconds of samples, 0 if there's no good answer
      float bpm = hr::getBPM();

      // live mode: prints "live,bpm,angle" (bpm 0 = no answer this second)
      if (live) Serial.printf("live,%.1f,%.1f\n", bpm, latest_angle);

      if (bpm) {
        bpm_sum += bpm;
        valid_seconds++;
      }
    }

    // every 5 seconds: save the average angle
    if (samples % (ANGLE_SECONDS * hr::RATE) == 0) {
      logs::addAngle(angle_sum / angle_count); // adds "time,angle" to /angle.csv
      angle_sum = 0;
      angle_count = 0;
    }

    // once a minute: save the average bpm
    if (samples % (60 * hr::RATE) == 0) {
      // 0 if there was no answer the whole minute
      float avg = valid_seconds ? bpm_sum / valid_seconds : 0;

      // adds "time,avg_bpm,valid_seconds" to /hr.csv
      logs::addBpm(avg, valid_seconds);
      bpm_sum = 0;
      valid_seconds = 0;
    }
  }
}
