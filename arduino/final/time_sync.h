#pragma once

#include <WiFi.h>
#include <time.h>

namespace time_sync {
    // wifi is only used at startup to set the clock
    const char *WIFI_NAME = "your wifi name";
    const char *WIFI_PASSWORD = "your wifi password";

    // new york time, handles daylight saving
    const char *TIMEZONE = "EST5EDT,M3.2.0,M11.1.0";

    // days run 3 pm to 3 pm like the paper
    const int DAY_END_HOUR = 15;

    // prints a time like 9:59 pm
    void printTime(time_t t) {
        struct tm local;
        localtime_r(&t, &local);

        // 0 and 12 show as 12
        int hour_12 = local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12;
        Serial.printf("%d:%02d %s", hour_12, local.tm_min, local.tm_hour < 12 ? "am" : "pm");
    }

    // prints a line like "sleep: 9:59 pm to 6:06 am"
    void printRange(const char *label, time_t start, time_t end) {
        Serial.print(label);
        Serial.print(": ");
        printTime(start);
        Serial.print(" to ");
        printTime(end);
        Serial.println();
    }

    // connects to wifi, sets the clock, then turns wifi off to save power
    // the esp32 keeps counting the time after that as long as it stays on
    // false if wifi or the time server didn't answer
    bool sync() {
        WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

        // give it 20 seconds
        for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);
        if (WiFi.status() != WL_CONNECTED) return false;

        configTzTime(TIMEZONE, "pool.ntp.org");

        // waits a few seconds for the time to come in
        struct tm now;
        if (!getLocalTime(&now)) return false;

        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        return true;
    }

    // most recent 3 pm
    time_t lastDayEnd() {
        time_t now = time(nullptr);
        struct tm t;
        localtime_r(&now, &t);

        // before 3 pm the last full day ended yesterday
        // mktime fixes day 0 and daylight saving
        if (t.tm_hour < DAY_END_HOUR) t.tm_mday--;
        t.tm_hour = DAY_END_HOUR;
        t.tm_min = 0;
        t.tm_sec = 0;
        t.tm_isdst = -1;
        return mktime(&t);
    }
}
