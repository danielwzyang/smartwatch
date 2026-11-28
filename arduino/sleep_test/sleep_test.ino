#include <LittleFS.h>
#include "sleep.h"

// files from tools/get_big_ideas.py, uploaded with the littlefs upload tool
// one line per minute
const char *hr_path = "/test_hr.csv";

// one line per 5 seconds
const char *angle_path = "/test_angle.csv";
const int ANGLE_SECONDS = 5;

// global so they don't live on the stack
float hr_data[sleep_detection::MAX_MINUTES];
float angle_data[sleep_detection::MAX_EPOCHS];

// reads the value after the first comma of every line into out
// returns how many lines it read
int load_log(const char *path, float *out) {
  File f = LittleFS.open(path, "r");

  if (!f) {
    Serial.print("no file: ");
    Serial.println(path);
    return 0;
  }

  // skip the column names and the boot line
  f.readStringUntil('\n');
  f.readStringUntil('\n');

  int n = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    // toFloat stops at the next comma
    out[n++] = line.substring(line.indexOf(',') + 1).toFloat();
  }

  f.close();
  return n;
}

void run_test() {
  int n = load_log(hr_path, hr_data);
  int m = load_log(angle_path, angle_data);
  Serial.printf("%d minutes of heart rate, %d angles\n", n, m);

  // 0 bpm means no reading that minute
  for (int i = 0; i < n; i++)
    if (hr_data[i] == 0) hr_data[i] = NAN;

  // first lines are written 60 and 5 seconds after boot
  sleep_detection::Result r = sleep_detection::detectSleep(hr_data, n, 60, angle_data, m, ANGLE_SECONDS);

  if (!r.valid) {
    Serial.println("no answer");
    return;
  }

  // times as hours:minutes since the recording started
  Serial.printf("threshold: %.1f bpm\n", r.threshold);
  Serial.printf("sleep: %ld:%02ld to %ld:%02ld after the start\n",
                r.sleep_start / 3600, r.sleep_start % 3600 / 60, r.sleep_end / 3600, r.sleep_end % 3600 / 60);
  Serial.printf("inactivity bouts: %d, %.1f hours\n", r.num_sibs, r.sib_seconds / 3600.0);
}

void fail(const char *msg) {
  while (true) {
    Serial.println(msg);
    delay(1000);
  }
}

void setup() {
  Serial.begin(115200);

  // sensors are off, this only reads the uploaded files
  if (!LittleFS.begin()) fail("littlefs failed");
}

void loop() {
  // serial commands: t = run sleep detection on the test files
  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 't') run_test();
    else if (cmd == 'x') Serial.println("sleep test running.");
  }
}
