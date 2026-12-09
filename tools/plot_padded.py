import matplotlib.pyplot as plt
import numpy as np
from sleep_copy import detect_sleep, sleep_quality

# emmitt's night, older sketch so times are seconds since the watch started
hr_file = "data/sample/120726_hr.csv"
angle_file = "data/sample/120726_aa.csv"
start = 11 # watch started ~2 am = 11 hours after 3 pm

# sleep.h needs a full 3 pm to 3 pm day, so fill the rest with fake awake data
# fake heart rate is high and jumpy, fake angle moves more than 5 degrees every reading
rng = np.random.default_rng(1)
hr = rng.normal(80, 8, 24 * 60)
angle = rng.uniform(-90, 90, 24 * 720)
real = np.zeros(24 * 60, bool)

with open(hr_file) as f:
    for line in f:
        if line[0].isdigit():
            t, b, _ = line.split(",")
            i = int(t) // 60 + start * 60
            hr[i] = float(b) or np.nan # 0 = no reading
            real[i] = True

with open(angle_file) as f:
    for line in f:
        if line[0].isdigit():
            t, a = line.split(",")
            angle[int(t) // 5 + start * 720] = float(a)

threshold, block, s, e, bouts = detect_sleep(hr, angle)

# minutes since 3 pm -> "2:39 am"
def clock(m):
    h = (m // 60 + 15) % 24
    return f"{h % 12 or 12}:{m % 60:02d} {'am' if h < 12 else 'pm'}"

asleep, window, percent, interruptions, interruption_minutes = sleep_quality(s, e, bouts)
title = f"sleep: {clock(s)} to {clock(e)}\nasleep: {asleep:.1f} hours of {window:.1f} ({percent:.1f}%), interruptions: {interruptions}, {interruption_minutes:.0f} minutes"
print("threshold", threshold)
print(title)

# graph same as plot_sleep.py, x = hours since 3 pm
hr_time = np.arange(24 * 60) / 60
angle_time = np.arange(24 * 720) / 720

# % of each minute (12 angles) where the angle moved more than 5 degrees, the bouts' limit
moving = np.abs(np.diff(angle)) > 5
activity = moving[:len(moving) // 12 * 12].reshape(-1, 12).mean(axis=1) * 100
activity_time = angle_time[::12][:len(activity)]

figure, (top, middle, bottom) = plt.subplots(3, 1, sharex=True, figsize=(12, 8))

top.plot(hr_time, hr, color="black", linewidth=0.8)
top.set_ylabel("heart rate (bpm)")
middle.plot(angle_time, angle, color="black", linewidth=0.4)
middle.set_ylabel("wrist angle (degrees)")
bottom.fill_between(activity_time, activity, color="black")
bottom.set_ylabel("% of minute moving")

top.axhline(threshold, color="gray", linestyle="--", label="heart rate threshold")
top.axvspan(block[0] / 60, block[1] / 60, ymin=0.94, color="orange", label="low heart rate block") # bar along the top
for graph in (top, middle, bottom):
    graph.axvspan(s / 60, e / 60, color="purple", alpha=0.15, label="predicted sleep" if graph == top else None)
    graph.fill_between(hr_time, 0, 1, where=~real, color="gray", alpha=0.3, linewidth=0, transform=graph.get_xaxis_transform(), label="fake awake data" if graph == top else None)
for bout in bouts:
    middle.axvspan(*bout, color="green", alpha=0.3, linewidth=0, label="inactivity bout" if bout == bouts[0] else None)
for i in range(len(bouts) - 1):
    middle.axvspan(bouts[i][1], bouts[i + 1][0], color="red", alpha=0.5, linewidth=0, label="interruption" if i == 0 else None)

figure.legend(loc="upper center", ncol=6)
figure.suptitle(title, y=0.94)
plt.xticks(range(0, 25, 3), ["3 pm", "6 pm", "9 pm", "12 am", "3 am", "6 am", "9 am", "12 pm", "3 pm"])
plt.xlim(0, 24)
plt.show()

