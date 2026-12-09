# smartwatch

esp32 smartwatch that measures heart rate and detects sleep

- board: seeed xiao esp32c3 ("XIAO_ESP32C3" in arduino ide)
- sensors: max30101 (ppg), lsm6dsox (accelerometer), both on i2c: sda = d4 (gpio 6), scl = d5 (gpio 7)
- arduino libraries: SparkFun MAX3010x, Adafruit LSM6DS
- python: `pip install numpy pandas scipy matplotlib pyserial`

## structure

```
arduino/
  final/        the watch
  sleep_test/   runs sleep detection on a dataset night
  csv_save/     older logger (seconds since boot)
  bpm_read/     prints heart rate every second
  ppg_read/     prints raw ppg values
data/
  sample/       our recordings (120726 = emmitt's night)
  big_ideas/    test nights from make dataset
tools/          python scripts, run with make
```

## final/

| file | does |
| --- | --- |
| `final.ino` | reads sensors at 50 hz, saves averages, serial commands |
| `heartrate.h` | heart rate |
| `sleep.h` | sleep detection |
| `sleep_quality.h` | sleep quality |
| `logs.h` | csv files in flash (`/hr.csv` every minute, `/angle.csv` every 5 s, `/sleep.csv`) |
| `time_sync.h` | gets the time over wifi at startup (set wifi name and password at the top) |

serial (115200):

| key | does |
| --- | --- |
| `d` | print logs |
| `c` | clear logs |
| `s` | sleep detection + quality on the last 3 pm to 3 pm day |
| `l` / `q` | start / stop live mode (`live,bpm,angle` every second) |
| `x` | check it's running |

## algorithms

heart rate ([paper](https://doi.org/10.3390/s20061783)):
1. bandpass filter 0.5 to 2.5 hz
2. mark movement from the accelerometer, drop samples with no skin contact
3. find peaks in the last 10 s (modified ampd)
4. keep gaps between peaks with no movement
5. bpm = 60 / median gap

sleep detection ([heart rate paper](https://doi.org/10.1038/s41598-022-11792-7), [wrist angle paper](https://doi.org/10.1371/journal.pone.0142533)):
1. threshold = 32.5th percentile of the day's heart rate
2. minutes under the threshold = possible sleep
3. longest block of possible sleep = the night (close blocks merged)
4. move start and end to where heart rate gets jumpy
5. inactivity bouts = 5+ min where wrist angle changes under 5 degrees

sleep quality ([paper](https://pmc.ncbi.nlm.nih.gov/articles/PMC6113241/)):
- asleep = time in inactivity bouts
- interruptions = gaps between bouts
- percentage = asleep / sleep window

## tools

| command | script | does |
| --- | --- | --- |
| `make live` | `plot_live.py` | realtime heart rate and angle (final) |
| `make logs` | `plot_logs.py` | graph the watch's logs (final) |
| `make emmitt` | `plot_padded.py` | sleep graph for emmitt's night, padded to a full day with fake awake data |
| `make sleep` | `plot_sleep.py` | run sleep_test and graph it |
| `make dataset` | `get_big_ideas.py` | download one big ideas night |
| `make bandpass` | `bandpass.py` | print filter numbers for `heartrate.h` |

`sleep_copy.py` = python copy of `sleep.h` + `sleep_quality.h`, used by `plot_padded.py`

settings are at the top of each script (serial port `/dev/ttyACM0`)

## data

- [big ideas glycemic wearable](https://physionet.org/content/big-ideas-glycemic-wearable/)
- [PPG-DaLiA](https://doi.org/10.24432/C53890) (Reiss et al., 2019, CC BY 4.0)

