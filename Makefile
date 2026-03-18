CXX = g++
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -I.

all: simulator

simulator: web_simulator.cpp
	$(CXX) $(CXXFLAGS) -o web_simulator web_simulator.cpp

run: simulator
	@echo "Generating JSON Configurations..."
	python3 generate_configs.py
	@for config in configs/*.json; do \
		name=$$(basename $$config .json); \
		echo "Running simulator for $$name..."; \
		mkdir -p $$name/plots; \
		./web_simulator $$config; \
	done

plot: run
	@echo "Checking python dependencies..."
	python3 -c "import pandas, matplotlib" || (echo "Please install pandas and matplotlib (pip install pandas matplotlib)" && exit 1)
	@for config in configs/*.json; do \
		name=$$(basename $$config .json); \
		echo "Plotting results for $$name..."; \
		python3 plot_results.py $$name; \
	done

clean:
	rm -rf web_simulator configs */results.csv */plots *.png

.PHONY: all run plot clean
