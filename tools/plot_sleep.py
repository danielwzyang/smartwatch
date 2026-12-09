import matplotlib.pyplot as plt
import serial

port = "/dev/ttyACM0"
rate = 115200
folder = "data/big_ideas/009/2020-03-24" # same files that are on the watch

# "9:59 pm" -> hours since 3 pm (the test files start at 3 pm)
def hours(clock):
    time, half = clock.split()
    h, m = time.split(":")
    h = int(h) % 12 + (12 if half == "pm" else 0)
    return (h + int(m) / 60 - 15) % 24

# "sleep: 9:59 pm to 6:06 am" -> (6.98, 15.1)
def span(line):
    start, end = line.split(": ")[1].split(" to ")
    return hours(start), hours(end)

# run sleep_test on the watch
monitor = serial.Serial(port, rate)
monitor.write(b"t")

title = "no answer"
quality = ""
threshold = block = sleep = None
bouts = []
while True:
    line = monitor.readline().decode().strip()
    print(line)
    if line == "done":
        break
    if line.startswith("threshold"):
        threshold = float(line.split()[1])
    if line.startswith("low heart rate block"):
        block = span(line)
    if line.startswith("sleep"):
        sleep = span(line)
        title = line
    if line.startswith("bout"):
        bouts.append(span(line))
    if line.startswith("asleep") or line.startswith("interruptions"):
        quality += line + "  "

# raw data, x = hours since 3 pm
hr_time, bpm = [], []
for line in open(f"{folder}/test_hr.csv"):
    if line[0].isdigit():
        seconds, avg, valid = line.split(",")
        hr_time.append(int(seconds) / 3600)
        bpm.append(float(avg) or None) # 0 = no reading, leave a gap

angle_time, angle = [], []
for line in open(f"{folder}/test_angle.csv"):
    if line[0].isdigit():
        seconds, avg = line.split(",")
        angle_time.append(int(seconds) / 3600)
        angle.append(float(avg))

# % of each minute (12 angles) where the angle moved more than 5 degrees, the bouts' limit
moving = [abs(angle[i] - angle[i - 1]) > 5 for i in range(1, len(angle))]
activity = [sum(moving[i:i + 12]) / 12 * 100 for i in range(0, len(moving), 12)]
activity_time = angle_time[::12][:len(activity)]

figure, (top, middle, bottom) = plt.subplots(3, 1, sharex=True, figsize=(12, 8))

top.plot(hr_time, bpm, color="black", linewidth=0.8)
top.set_ylabel("heart rate (bpm)")
middle.plot(angle_time, angle, color="black", linewidth=0.4)
middle.set_ylabel("wrist angle (degrees)")
bottom.fill_between(activity_time, activity, color="black")
bottom.set_ylabel("% of minute moving")

if threshold:
    top.axhline(threshold, color="gray", linestyle="--", label="heart rate threshold")
if block:
    top.axvspan(*block, ymin=0.94, color="orange", label="low heart rate block") # bar along the top
if sleep:
    for graph in (top, middle, bottom):
        graph.axvspan(*sleep, color="purple", alpha=0.15, label="predicted sleep" if graph == top else None)
for bout in bouts:
    middle.axvspan(*bout, color="green", alpha=0.3, linewidth=0, label="inactivity bout" if bout == bouts[0] else None)
# gaps between bouts = interruptions (wrist moved during the night)
for i in range(len(bouts) - 1):
    middle.axvspan(bouts[i][1], bouts[i + 1][0], color="red", alpha=0.5, linewidth=0, label="interruption" if i == 0 else None)

figure.legend(loc="upper center", ncol=5)
figure.suptitle(title + "\n" + quality, y=0.94)
plt.xticks(range(0, 25, 3), ["3 pm", "6 pm", "9 pm", "12 am", "3 am", "6 am", "9 am", "12 pm", "3 pm"])
plt.xlim(0, 24)
plt.show()

