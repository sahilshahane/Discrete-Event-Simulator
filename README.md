# Discrete Event Simulation Analysis of a Web Application

This repository contains our C++ discrete event simulator source code, post-processing scripts, and generated results acting as our Functional Demo and Submission for Assignment 2.

## Team Members
- [Name 1]
- [Name 2]

## Files Provided
- `web_simulator.cpp`: The main discrete event simulation program written natively in C++ using Object-Oriented Event subclasses, abstracting the multi-core multi-threaded system architecture.
- `plot_results.py`: Python script utilizing Pandas and Matplotlib to post-process simulation traces output dumps (`results.csv`) and generates PDF-ready PNG graphs.
- `Makefile`: Script to automate the compilation, execution, and graph-generation procedures.
- `slides_content.md`: Text layout to be converted or imported into your slide generator of choice to fit the required PDF-slides requirement.

## Prerequisites
To compile and generate outputs, the following must be installed:
- `g++` (C++11 compatible or higher)
- `python3` with `pandas` and `matplotlib` packages
  - Install via `pip3 install pandas matplotlib`

## Generating Results & Graphs Automatically
You can use `make plot` which will automatically:
1. Compile the simulator optimally natively (`g++ -O3`).
2. Run the executable (`./web_simulator`) and execute baseline traces followed by standard multi-run evaluations across heavily varying load parameters (`users=[10..1000]`).
3. Dump measurements into `results.csv`.
4. Trigger `python3 plot_results.py` to convert those measurements into corresponding graph image files natively.

Run:
```bash
make plot
```

Output Graphs generated:
- `avg_response_time.png` (Displays Response Time bounds w/ 95% CI vs users)
- `throughput.png` (Displays System Goodput/Badput bounds vs users)
- `drop_rate.png` (Displays request-timeout rates vs users)
- `core_utilization.png` (Displays mean CPU-core allocations bounding bounds)

## Viewing Code Outputs
Console output contains a small `[TRACE]` log showcasing functional Event loop structures, proving system context switches, user timeouts, requests starting, and thread round-robin queues scheduling. 

### To clean workspace
```bash
make clean
```
