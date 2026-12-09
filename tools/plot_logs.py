from datetime import datetime

import matplotlib.pyplot as plt
import serial

port = "/dev/ttyACM0"
rate = 115200

with serial.Serial(port, rate, timeout=2) as monitor:
    monitor.write(b"qd") # stop live mode if it was left on, then print hr.csv, angle.csv, sleep.csv

    hr_t, bpm, angle_t, angle = [], [], [], []
    file = None
    while True:
        line = monitor.readline().decode().strip()
        if not line: # quiet for 2 seconds = done
            break
        if line.startswith("time,avg_bpm"):
            file = "hr"
        elif line.startswith("time,avg_angle"):
            file = "angle"
        elif line.startswith("day_end"):
            file = "sleep" # not plotted
        elif line[0].isdigit() and file == "hr":
            t, b, _ = line.split(",")
            hr_t.append(datetime.fromtimestamp(int(t)))
            bpm.append(float(b) or None) # 0 = no reading
        elif line[0].isdigit() and file == "angle":
            t, a = line.split(",")
            angle_t.append(datetime.fromtimestamp(int(t)))
            angle.append(float(a))

fig, axs = plt.subplots(2, 1, sharex=True)
axs[0].plot(hr_t, bpm)
axs[0].set_ylabel("bpm")
axs[1].plot(angle_t, angle, linewidth=0.5)
axs[1].set_ylabel("wrist angle")
plt.show()
