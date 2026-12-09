import matplotlib.pyplot as plt
import serial

port = "/dev/ttyACM0"
rate = 115200
window = 60 # seconds shown

with serial.Serial(port, rate, timeout=0.1) as monitor:
    monitor.write(b"l") # live mode, watch prints "live,bpm,angle" every second

    plt.ion() # realtime
    fig, axs = plt.subplots(2, 1, sharex=True)
    hr_line, = axs[0].plot([], [])
    angle_line, = axs[1].plot([], [])
    axs[0].set_ylabel("bpm")
    axs[0].set_ylim(40, 140)
    axs[1].set_ylabel("wrist angle")
    axs[1].set_ylim(-90, 90)

    bpm, angle = [], []
    while plt.fignum_exists(fig.number):
        line = monitor.readline().decode().strip()
        if line.startswith("live,"):
            _, b, a = line.split(",")
            bpm.append(float(b) or None) # 0 = no reading
            angle.append(float(a))
            hr_line.set_data(range(len(bpm)), bpm)
            angle_line.set_data(range(len(angle)), angle)
            axs[1].set_xlim(max(0, len(bpm) - window), max(window, len(bpm)))
        plt.pause(0.01)

    monitor.write(b"q") # back to normal
