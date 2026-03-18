import pandas as pd
import matplotlib.pyplot as plt
import sys
import os

if len(sys.argv) > 1:
    dist_name = sys.argv[1]
else:
    dist_name = "exponential"

csv_file = f"{dist_name}/results.csv"

try:
    df = pd.read_csv(csv_file)
    print(f"Loaded simulation results for {dist_name}. Generating graphs...")

    # 1. Avg Response Time
    plt.figure(figsize=(10,6))
    plt.errorbar(df['num_users'], df['avg_resp'], yerr=df['resp_ci'], fmt='-o', capsize=5, ecolor='red', markerfacecolor='blue')
    plt.title(f'Average Response Time vs Number of Users ({dist_name.capitalize()})')
    plt.xlabel('Number of Users')
    plt.ylabel('Avg Response Time (s)')
    plt.grid(True)
    plt.savefig(f'{dist_name}/plots/avg_response_time.png')
    plt.close()

    # 2. Goodput/Badput/Throughput
    plt.figure(figsize=(10,6))
    plt.plot(df['num_users'], df['goodput'], label='Goodput', marker='o')
    plt.plot(df['num_users'], df['badput'], label='Badput', marker='x')
    plt.plot(df['num_users'], df['throughput'], label='Total Throughput', marker='s')
    plt.title(f'System Processing Rates vs Number of Users ({dist_name.capitalize()})')
    plt.xlabel('Number of Users')
    plt.ylabel('Requests / s')
    plt.legend()
    plt.grid(True)
    plt.savefig(f'{dist_name}/plots/throughput.png')
    plt.close()

    # 3. Request Drop Rate
    plt.figure(figsize=(10,6))
    plt.plot(df['num_users'], df['drop_rate'], marker='d', color='darkred')
    plt.title(f'Request Time-Out / Drop Rate vs Number of Users ({dist_name.capitalize()})')
    plt.xlabel('Number of Users')
    plt.ylabel('Drop Rate (Timeouts / s)')
    plt.grid(True)
    plt.savefig(f'{dist_name}/plots/drop_rate.png')
    plt.close()

    # 4. Average Core Utilization
    plt.figure(figsize=(10,6))
    plt.plot(df['num_users'], df['core_util'] * 100, marker='o', color='forestgreen')
    plt.title(f'Average Core CPU Utilization vs Number of Users ({dist_name.capitalize()})')
    plt.xlabel('Number of Users')
    plt.ylabel('Utilization (%)')
    plt.grid(True)
    plt.savefig(f'{dist_name}/plots/core_utilization.png')
    plt.close()

    print(f"Success: Generated plots for {dist_name}.")

except FileNotFoundError:
    print(f"Error: '{csv_file}' not found. Please run the compiled simulator first before plotting.")
