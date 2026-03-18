import json
import os

os.makedirs('configs', exist_ok=True)

# user_counts = [10, 20, 40, 80, 160, 200, 320, 400, 600, 800, 1000]
user_counts = [2]

base_config = {
    "user_counts": user_counts,
    "num_cores": 1,
    "context_switch": 5,
    "max_queue_size": 100,
    "think_min": 1000,
    "think_max": 3000,
    "timeout_min": 2000,
    "timeout_max": 5000,
    "timeout_request_retry": False,
    "service_dist": "exponential",
    "service_param1": 200,
    "service_param2": 500,
    "num_requests_per_user": 1,
    "num_runs": 1
}

configs = {
    # "baseline": {
        
    # },
    # "uniform_dist": {"service_dist": "uniform"},
    # "constant_dist": {"service_dist": "constant"},
    # "high_threads": {"max_threads": 200, "user_counts": user_counts},
    # "more_cores": {"num_cores": 1, "user_counts": user_counts},
    # "small_quantum": {"quantum": 10}

    "custom": {
        "trace_options": ["think", "service"],
        "num_cores": 1,
        "context_switch": 5,
        # "quantum": 10,
        "max_queue_size": 100,
        "think_min": 0,
        "think_max": 0,
        "timeout_min": 2000,
        "timeout_max": 5000,
        "timeout_request_retry": False,
        "service_dist": "constant",
        "service_param1": 200,
        "service_param2": 500,
        "num_requests_per_user": 2,
        "num_runs": 1
    }
}

for name, overrides in configs.items():
    cfg = base_config.copy()
    cfg.update(overrides)
    with open(f"configs/{name}.json", "w") as f:
        json.dump(cfg, f, indent=4)
        
print("Successfully generated configurations in configs/*.json")
