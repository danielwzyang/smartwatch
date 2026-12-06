#include <LittleFS.h>
#include "sleep.h"
#include "sleep_quality.h"

// files from tools/get_big_ideas.py, uploaded with the littlefs upload tool
// one line per minute
const char *hr_path = "/test_hr.csv";

// one line per 5 seconds
const char *angle_path = "/test_angle.csv";
const int ANGLE_SECONDS = 5;

// the test files always start at 3 pm
const int START_HOUR = 15;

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

// prints seconds since the start as a clock time like 9:59 pm
void print_time(long seconds) {
  int minutes = seconds / 60 % 60;
  int hour = (START_HOUR + seconds / 3600) % 24;

  // 0 and 12 show as 12
  int hour_12 = hour % 12 == 0 ? 12 : hour % 12;
  Serial.printf("%d:%02d %s", hour_12, minutes, hour < 12 ? "am" : "pm");
}

// prints a line like "sleep: 9:59 pm to 6:06 am"
void print_range(const char *label, long start, long end) {
  Serial.print(label);
  Serial.print(": ");
  print_time(start);
  Serial.print(" to ");
  print_time(end);
  Serial.println();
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

  if (!r.valid) Serial.println("no answer");
  else {
    Serial.printf("threshold: %.1f bpm\n", r.threshold);
    print_range("low heart rate block", r.block_start, r.block_end);
    print_range("sleep", r.sleep_start, r.sleep_end);
    Serial.printf("inactivity bouts: %d, %.1f hours\n", r.num_sibs, r.sib_seconds / 3600.0);

    sleep_quality::Result q = sleep_quality::getQuality(r);

    if (!q.valid) Serial.println("no sleep quality");
    else {
      Serial.printf("asleep: %.1f hours of %.1f (%.1f%%)\n", q.sleep_minutes / 60, q.window_minutes / 60, q.sleep_percentage);
      Serial.printf("interruptions: %d, %.0f minutes\n", q.interruptions, q.interruption_minutes);
    }

    for (int i = 0; i < r.num_sibs; i++)
      print_range("bout", sleep_detection::sib_starts[i], sleep_detection::sib_ends[i]);
  }

  // lets tools/plot_sleep.py know the output is over
  Serial.println("done");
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
