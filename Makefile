.PHONY: dataset sleep bandpass live logs emmitt

dataset:
	python3 tools/get_big_ideas.py

sleep:
	python3 tools/plot_sleep.py

bandpass:
	python3 tools/bandpass.py

live:
	python3 tools/plot_live.py

logs:
	python3 tools/plot_logs.py

emmitt:
	python3 tools/plot_padded.py

