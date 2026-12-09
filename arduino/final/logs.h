#pragma once

#include <LittleFS.h>
#include <math.h>
#include <time.h>
#include "sleep.h"
#include "sleep_quality.h"

namespace logs {
    // times are unix seconds (seconds since 1970), from the clock synced at startup
    // one line per minute
    const char *HR_PATH = "/hr.csv";
    const char *HR_HEADER = "time,avg_bpm,valid_seconds";

    // one line per 5 seconds
    const char *ANGLE_PATH = "/angle.csv";
    const char *ANGLE_HEADER = "time,avg_angle";

    // one line every time sleep is run
    const char *SLEEP_PATH = "/sleep.csv";
    const char *SLEEP_HEADER = "day_end,sleep_start,sleep_end,asleep_minutes,interruptions,interruption_minutes,sleep_percentage";

    // prints one log file over serial
    void dump_log(const char *path) {
        File f = LittleFS.open(path, "r");

        if (!f) {
            Serial.print("no file: ");
            Serial.println(path);
            return;
        }

        while (f.available()) Serial.write(f.read());

        f.close();
    }

    void dumpAll() {
        dump_log(HR_PATH);
        dump_log(ANGLE_PATH);
        dump_log(SLEEP_PATH);
    }

    // starts the log over with just the column names
    void clear_log(const char *path, const char *header) {
        File f = LittleFS.open(path, "w");
        f.println(header);
        f.close();
    }

    void clearAll() {
        clear_log(HR_PATH, HR_HEADER);
        clear_log(ANGLE_PATH, ANGLE_HEADER);
        clear_log(SLEEP_PATH, SLEEP_HEADER);
        Serial.println("logs cleared");
    }

    void append_line(const char *path, const char *line) {
        File f = LittleFS.open(path, "a");
        f.println(line);
        f.close();
    }

    // starts the file system and makes any missing log files
    // false if littlefs failed
    bool begin() {
        // formatOnFail = true
        // the first time the fs starts there's nothing to mount so littlefs will format it
        if (!LittleFS.begin(true)) return false;

        // brand new files: write the column names first
        if (!LittleFS.exists(HR_PATH)) clear_log(HR_PATH, HR_HEADER);
        if (!LittleFS.exists(ANGLE_PATH)) clear_log(ANGLE_PATH, ANGLE_HEADER);
        if (!LittleFS.exists(SLEEP_PATH)) clear_log(SLEEP_PATH, SLEEP_HEADER);
        return true;
    }

    void addBpm(float avg, int valid_seconds) {
        char line[40];
        snprintf(line, sizeof(line), "%ld,%.1f,%d", (long) time(nullptr), avg, valid_seconds);
        append_line(HR_PATH, line);
    }

    void addAngle(float angle) {
        char line[40];
        snprintf(line, sizeof(line), "%ld,%.1f", (long) time(nullptr), angle);
        append_line(ANGLE_PATH, line);
    }

    // day_end = the 3 pm the day ended on
    // no answer still gets a line so there's no hole in the log
    void addSleep(long day_end, const sleep_detection::Result &r, const sleep_quality::Result &q) {
        char line[100];

        if (!r.valid || !q.valid) snprintf(line, sizeof(line), "%ld,,,,,,", day_end);
        else snprintf(line, sizeof(line), "%ld,%ld,%ld,%.1f,%d,%.1f,%.1f", day_end, r.sleep_start, r.sleep_end, q.sleep_minutes, q.interruptions, q.interruption_minutes, q.sleep_percentage);

        append_line(SLEEP_PATH, line);
    }

    // reads one day of a csv file into out, starting at start
    // each line is an average over the step seconds before its time
    // so a line at time t goes in out[(t - start - 1) / step]
    // ex: step = 60, the line saved at start + 60 goes in out[0], start + 120 in out[1]
    // spots with no line stay NAN
    void loadDay(const char *path, float *out, int size, long start, int step) {
        for (int i = 0; i < size; i++) out[i] = NAN;

        File f = LittleFS.open(path, "r");
        if (!f) return;

        while (f.available()) {
            String line = f.readStringUntil('\n');
            if (!isDigit(line[0])) continue; // column names

            // toInt and toFloat stop at the next comma
            long t = line.toInt();
            if (t <= start || t > start + (long) size * step) continue; // other days

            out[(t - start - 1) / step] = line.substring(line.indexOf(',') + 1).toFloat();
        }

        f.close();
    }
}
