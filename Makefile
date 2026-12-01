.PHONY: dataset sleep bandpass

dataset:
	python3 tools/get_big_ideas.py

sleep:
	python3 tools/plot_sleep.py

bandpass:
	python3 tools/bandpass.py

