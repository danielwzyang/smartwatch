// heart rate paper: https://doi.org/10.1038/s41598-022-11792-7
// wrist angle paper: https://doi.org/10.1371/journal.pone.0142533

#pragma once

#include <math.h>
#include <algorithm>

namespace sleep_detection {
    // one day of data
    // one heart rate per minute, one angle every 5 seconds
    const int MAX_MINUTES = 24 * 60;
    const int ANGLE_SECONDS = 5;
    const int MAX_EPOCHS = MAX_MINUTES * 60 / ANGLE_SECONDS;

    // need at least this many minutes of heart rate to trust the threshold
    // our choice, not from the paper
    const int MIN_VALID_MINUTES = 12 * 60;

    // minutes at or below this percentile of the day's heart rate count as possible sleep
    // 32.5th percentile from paper
    const float HR_QUANTILE = 0.325;

    // sleep blocks need to be longer than this (minutes)
    // throws out short rests like sitting on the couch
    const int MIN_SLEEP_BLOCK = 20;

    // blocks closer than this get merged (minutes)
    // so a 3am bathroom trip doesn't split the night in two
    const int MERGE_GAP = 90;

    // heart rate is jumpy when awake and steady when asleep
    // volatility = standard deviation of the last 10 minutes
    // 6 bpm from paper
    const float VOLATILITY_THRESHOLD = 6;

    // how far to look around the start and end of sleep for high volatility (minutes before, after)
    // the paper says 240 / 60 for both, but the authors' code (hypnospy) uses 1 / 120 for the end
    // with 240 before, an awakening in the last 4 hours of the night gets picked as the end
    const int ONSET_BEFORE = 240, ONSET_AFTER = 60;
    const int OFFSET_BEFORE = 1, OFFSET_AFTER = 120;

    // wrist counts as still if the angle changes by at most this much between neighboring readings (degrees)
    // 5 degrees from paper
    const float ANGLE_THRESHOLD = 5;

    // still periods need to last at least this long to count as an inactivity bout (seconds)
    // 5 minutes from paper
    const long MIN_INACTIVITY = 5 * 60;

    // most bouts that fit in a day, since each one is at least 5 minutes long
    const int MAX_SIBS = MAX_MINUTES * 60 / MIN_INACTIVITY;

    struct Result {
        // false if there's no answer
        bool valid;
        float threshold;
        // all times are seconds since the device started
        // longest low heart rate block before refining (step 3)
        long block_start, block_end;
        long sleep_start, sleep_end;
        int num_sibs;
        long sib_seconds;
    };

    // start and end of each bout, only the part inside the sleep window
    // outside of Result so it doesn't get copied around (288 bouts * 2 * 4 bytes)
    long sib_starts[MAX_SIBS], sib_ends[MAX_SIBS];

    // sample standard deviation of hr[i - 5] to hr[i + 4] (how pandas centers a 10 minute window)
    // skips missing minutes
    // NAN if there's less than 2 values
    float volatility(const float *hr, int n, int i) {
        float sum = 0, sum_sq = 0;
        int count = 0;

        for (int k = std::max(i - 5, 0); k <= std::min(i + 4, n - 1); k++) {
            if (isnan(hr[k])) continue;
            sum += hr[k];
            sum_sq += hr[k] * hr[k];
            count++;
        }

        if (count < 2) return NAN;

        // variance = (sum of squares - sum^2 / count) / (count - 1)
        // max with 0 because rounding can make it slightly negative
        return sqrtf(std::max(0.0f, (sum_sq - sum * sum / count) / (count - 1)));
    }

    // hr[i] = average bpm of minute i (NAN = no reading)
    // angle[j] = average angle of 5 seconds j
    // hr_t0, angle_t0 = seconds since the device started of hr[0] and angle[0]
    Result detectSleep(const float *hr, int n, long hr_t0, const float *angle, int m, long angle_t0) {
        Result r = {};

        // using static so it doesn't live on the stack
        // loop() and everything it calls share an 8kb stack (pretty small)
        static float sorted_hr[MAX_MINUTES];
        static bool smoothed[MAX_MINUTES];

        // step 1: find the threshold
        // copy the valid minutes so they can be sorted
        int valid = 0;
        for (int i = 0; i < n; i++)
            if (!isnan(hr[i])) sorted_hr[valid++] = hr[i];

        if (valid < MIN_VALID_MINUTES) return r; // not enough data

        std::sort(sorted_hr, sorted_hr + valid);

        // percentile falls between two sorted values so we interpolate (same as pandas)
        float pos = HR_QUANTILE * (valid - 1);
        int k = (int) pos;
        r.threshold = sorted_hr[k];
        if (k + 1 < valid) r.threshold += (pos - k) * (sorted_hr[k + 1] - sorted_hr[k]);

        // step 2: mark minutes at or below the threshold as possible sleep
        // smoothed with a 5 minute rolling median so one odd minute doesn't flip it
        // median of 0s and 1s is just whether there's more 1s than 0s
        // missing minutes don't vote, a tie counts as awake
        for (int i = 0; i < n; i++) {
            int votes = 0;
            for (int j = std::max(i - 2, 0); j <= std::min(i + 2, n - 1); j++)
                if (!isnan(hr[j])) votes += hr[j] <= r.threshold ? 1 : -1;

            smoothed[i] = votes > 0;
        }

        // step 3: find the longest sleep block
        // s, e = longest block so far
        // cur_s, cur_e = block we're building
        int s = -1, e = -1, cur_s = -1, cur_e = -1;
        for (int i = 0; i < n; ) {
            int j = i;
            // j keeps walking until the stretch of sleep that starts at i ends
            // if there's no sleep then j = i
            while (j < n && smoothed[j]) j++;

            // stretches that are too short get ignored
            if (j - i > MIN_SLEEP_BLOCK) {
                // close enough to the block we're building so merge them
                // otherwise start a new block
                if (cur_s >= 0 && i - cur_e - 1 < MERGE_GAP) cur_e = j - 1;
                else {
                    cur_s = i;
                    cur_e = j - 1;
                }

                if (s < 0 || cur_e - cur_s > e - s) {
                    s = cur_s;
                    e = cur_e;
                }
            }

            i = j + 1;
        }

        if (s < 0) return r; // no sleep block

        // saved to show what refining changes
        r.block_start = hr_t0 + s * 60L;
        r.block_end = hr_t0 + e * 60L;

        // step 4: refine the start and end with volatility
        // start = last jumpy minute around the start
        for (int i = std::min(n - 1, s + ONSET_AFTER); i >= std::max(0, s - ONSET_BEFORE); i--) {
            if (volatility(hr, n, i) >= VOLATILITY_THRESHOLD) {
                s = i;
                break;
            }
        }

        // end = first jumpy minute around the end
        for (int i = std::max(0, e - OFFSET_BEFORE); i <= std::min(n - 1, e + OFFSET_AFTER); i++) {
            if (volatility(hr, n, i) >= VOLATILITY_THRESHOLD) {
                e = i;
                break;
            }
        }

        r.sleep_start = hr_t0 + s * 60L;
        r.sleep_end = hr_t0 + e * 60L;

        if (r.sleep_end <= r.sleep_start) return r; // refining flipped them

        // step 5: find sustained inactivity bouts (sibs) inside the sleep window
        for (int i = 0; i + 1 < m; ) {
            int j = i;
            // j keeps walking while the wrist stays still
            while (j + 1 < m && fabsf(angle[j + 1] - angle[j]) <= ANGLE_THRESHOLD) j++;

            // angles i to j are one still period
            long bout_start = angle_t0 + (long) i * ANGLE_SECONDS;
            long bout_end = angle_t0 + (long) j * ANGLE_SECONDS;

            // long enough and overlaps the sleep window
            if (bout_end - bout_start >= MIN_INACTIVITY && bout_end > r.sleep_start && bout_start < r.sleep_end) {
                // only count the part inside the sleep window
                sib_starts[r.num_sibs] = std::max(bout_start, r.sleep_start);
                sib_ends[r.num_sibs] = std::min(bout_end, r.sleep_end);
                r.sib_seconds += sib_ends[r.num_sibs] - sib_starts[r.num_sibs];
                r.num_sibs++;
            }

            i = j + 1;
        }

        // low heart rate but no still periods probably isn't sleep
        r.valid = r.num_sibs > 0;
        return r;
    }
}
