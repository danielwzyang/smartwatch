# copy of sleep.h in python, to run on emmitt's data (his night is too short for the watch)
import numpy as np


# hr = bpm for each minute of the day (nan = no reading), angle = wrist angle every 5 seconds
# returns threshold, low heart rate block (minutes), sleep start and end (minutes), inactivity bouts (hours)
def detect_sleep(hr, angle):
    threshold = np.nanpercentile(hr, 32.5)

    low = np.where(np.isnan(hr), 0, np.where(hr <= threshold, 1, -1))
    low = np.convolve(low, np.ones(5), "same") > 0

    blocks = []
    i = 0
    while i < len(low):
        j = i
        while j < len(low) and low[j]:
            j += 1
        if j - i > 20:
            if blocks and i - blocks[-1][1] - 1 < 90:
                blocks[-1][1] = j - 1
            else:
                blocks.append([i, j - 1])
        i = j + 1
    s, e = max(blocks, key=lambda b: b[1] - b[0])
    block = (s, e)

    def jumpy(i):
        return np.nanstd(hr[max(i - 5, 0):i + 5], ddof=1) >= 6
    s = next((i for i in range(s + 60, s - 241, -1) if jumpy(i)), s)
    e = next((i for i in range(e - 1, e + 121) if jumpy(i)), e)

    bouts = []
    i = 0
    while i < len(angle) - 1:
        j = i
        while j < len(angle) - 1 and abs(angle[j + 1] - angle[j]) <= 5:
            j += 1
        a, b = max(i * 5, s * 60), min(j * 5, e * 60)
        if j * 5 - i * 5 >= 300 and b > a:
            bouts.append((a / 3600, b / 3600))
        i = j + 1

    return threshold, block, s, e, bouts


# copy of sleep_quality.h
# returns hours asleep, hours in the sleep window, % asleep, interruptions, interruption minutes
def sleep_quality(s, e, bouts):
    asleep = sum(b - a for a, b in bouts)
    window = (e - s) / 60
    gaps = [bouts[i + 1][0] - bouts[i][1] for i in range(len(bouts) - 1)]
    gaps = [g for g in gaps if g > 0]
    return asleep, window, asleep / window * 100, len(gaps), sum(gaps) * 60

