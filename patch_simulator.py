import re

with open('web_simulator.cpp', 'r') as f:
    code = f.read()

# Add last_valid_time to Simulator
code = code.replace("long long time_now = 0;", "long long time_now = 0;\n    long long last_valid_time = 0;")

# In Simulator::run, replace time_now = ev->time; logic
run_code = """
        long long event_count = 0;
        while (!events.empty())
        {
            Event *ev = events.top();
            events.pop();

            time_now = ev->time;
            
            bool meaningful = false;
            if (ev->name != "Timeout") {
                meaningful = true;
            } else {
                TimeoutEvent* te = static_cast<TimeoutEvent*>(ev);
                if (requests.find(te->req_id) != requests.end() && !requests[te->req_id]->completed) {
                    meaningful = true;
                }
            }
            if (meaningful) {
                last_valid_time = time_now;
            }

            // Console output traces"""

code = code.replace("""        long long event_count = 0;
        while (!events.empty())
        {
            Event *ev = events.top();
            events.pop();

            time_now = ev->time;

            // Console output traces""", run_code)

# Fix obs_time_sec calculation
code = code.replace('high_prec_float obs_time_sec = static_cast<high_prec_float>(sim.time_now) / 1000;', 'high_prec_float obs_time_sec = static_cast<high_prec_float>(sim.last_valid_time) / 1000;')

# In Simulator::run calculate core busy time using last_valid_time instead of time_now if it matters, actually time_now is fine for busy time, wait, last_valid_time is better.
code = code.replace('cores[i].busy_time += (time_now - cores[i].last_busy_start);', 'cores[i].busy_time += (last_valid_time - cores[i].last_busy_start);')
code = code.replace('cores[c_id].busy_time += (time_now - cores[c_id].last_busy_start);', 'cores[c_id].busy_time += (time_now - cores[c_id].last_busy_start);')

with open('web_simulator.cpp', 'w') as f:
    f.write(code)
