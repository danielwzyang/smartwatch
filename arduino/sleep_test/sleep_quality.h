// sleep quality paper: https://pmc.ncbi.nlm.nih.gov/articles/PMC6113241/
// wrist angle paper: https://doi.org/10.1371/journal.pone.0142533

#pragma once

#include "sleep.h"

namespace sleep_quality {
    // no extra thresholds, everything comes from sleep detection
    // sleep window = sleep_start to sleep_end
    // time asleep = time spent in inactivity bouts (sibs) inside the window

    struct Result {
        // false if there's no answer
        bool valid;
        // minutes in sibs
        float sleep_minutes;
        // minutes from sleep_start to sleep_end
        float window_minutes;
        // gaps between neighboring sibs (wrist moved)
        int interruptions;
        float interruption_minutes;
        // 0 - 100, % of the sleep window spent in sibs
        float sleep_percentage;
    };

    // sleep = result of sleep_detection::detectSleep
    // reads the bouts from sleep_detection::sib_starts and sib_ends
    // (already in order and clipped to the sleep window)
    Result getQuality(const sleep_detection::Result &sleep) {
        Result q = {};

        if (!sleep.valid) return q; // no sleep detected

        // step 1: time asleep = total length of the sibs
        long sleep_seconds = 0;
        for (int i = 0; i < sleep.num_sibs; i++)
            sleep_seconds += sleep_detection::sib_ends[i] - sleep_detection::sib_starts[i];

        // step 2: length of the sleep window
        long window_seconds = sleep.sleep_end - sleep.sleep_start;

        // step 3: interruptions = gaps between neighboring sibs
        long interruption_seconds = 0;
        for (int i = 0; i + 1 < sleep.num_sibs; i++) {
            long gap = sleep_detection::sib_starts[i + 1] - sleep_detection::sib_ends[i];

            if (gap > 0) {
                q.interruptions++;
                interruption_seconds += gap;
            }
        }

        // step 4: % of the window spent asleep
        if (window_seconds <= 0) return q; // empty window

        q.sleep_percentage = 100.0 * sleep_seconds / window_seconds;

        // step 5: can't sleep more than the window
        if (sleep_seconds <= 0 || sleep_seconds > window_seconds) return q;

        q.sleep_minutes = sleep_seconds / 60.0;
        q.window_minutes = window_seconds / 60.0;
        q.interruption_minutes = interruption_seconds / 60.0;
        q.valid = true;
        return q;
    }
}
