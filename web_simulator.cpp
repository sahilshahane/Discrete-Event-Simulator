#include <iostream>
#include <vector>
#include <queue>
#include <random>
#include <memory>
#include <unordered_map>
#include <string>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <limits>
#include <boost/multiprecision/cpp_dec_float.hpp>
#include "json.hpp"

using namespace std;
using json = nlohmann::json;
using high_prec_float = boost::multiprecision::cpp_dec_float_50;

enum class ServiceDist
{
    CONSTANT,
    UNIFORM,
    EXPONENTIAL
};

// System Configuration as per instructions
class Config
{
public:
    vector<int> user_counts;
    int num_cores = 4;
    long long max_threads = numeric_limits<long long>::max(); // Unlimited if not specified

    // Round-robin scheduling with context-switching overhead
    long long context_switch = 0;
    long long quantum = numeric_limits<long long>::max();        // Unlimited if not specified
    long long max_queue_size = numeric_limits<long long>::max(); // Unlimited if not specified

    // Think Time Distribution (Uniform)
    long long think_min = 1000;
    long long think_max = 3000;

    // Service Time Distribution (Exponential chosen by default)
    ServiceDist service_dist = ServiceDist::CONSTANT;
    long long service_param1 = 200; // Mean
    long long service_param2 = 500;

    // Request Timeout Distribution (Uniform)
    long long timeout_min = 2000; // Minimum wait
    long long timeout_max = 5000; // Maximum wait
    bool timeout_request_retry = false;

    // Simulation Break Condition
    int num_requests_per_user = 100;
    int num_runs = 5; // Statistical Multi-runs

    // Trace Filtering Options
    vector<string> trace_options = {"ThinkEnd", "CS_End", "ServiceEnd", "QuantumEnd", "Timeout"};
};

// Represents a web request moving through the system
class Request
{
public:
    int id;
    int user_id;
    long long arrival_time;
    long long service_time;
    long long remaining_time;
    long long timeout_time;

    long long total_cs_time = 0;

    bool completed = false;
    bool timed_out = false;
    int core_id = -1;
};

// Represents a standard closed-loop client/user
class User
{
public:
    int id;
    bool waiting = false;
    int current_req_id = -1;
    int requests_made = 0;
};

// Represents a multi-core machine CPU Core with Thread Affinity
class Core
{
public:
    int id;
    bool idle = true;
    int current_req_id = -1;

    long long busy_time = 0;
    long long last_busy_start = 0;
};

class Simulator;

// Base Event structure
class Event
{
public:
    long long time;
    string name;
    Event(long long t, string n) : time(t), name(n) {}
    virtual ~Event() = default;

    // Pure virtual process function for DES processing
    virtual void process(Simulator &sim) = 0;
};

class ThinkEndEvent : public Event
{
public:
    int user_id;
    ThinkEndEvent(long long t, int uid) : Event(t, "ThinkEnd"), user_id(uid) {}
    void process(Simulator &sim) override;
};
class ContextSwitchEndEvent : public Event
{
public:
    int req_id, core_id;
    ContextSwitchEndEvent(long long t, int rid, int cid) : Event(t, "CS_End"), req_id(rid), core_id(cid) {}
    void process(Simulator &sim) override;
};
class ServiceEndEvent : public Event
{
public:
    int req_id, core_id;
    ServiceEndEvent(long long t, int rid, int cid) : Event(t, "ServiceEnd"), req_id(rid), core_id(cid) {}
    void process(Simulator &sim) override;
};
class QuantumEndEvent : public Event
{
public:
    int req_id, core_id;
    QuantumEndEvent(long long t, int rid, int cid) : Event(t, "QuantumEnd"), req_id(rid), core_id(cid) {}
    void process(Simulator &sim) override;
};
class TimeoutEvent : public Event
{
public:
    int req_id;
    TimeoutEvent(long long t, int rid) : Event(t, "Timeout"), req_id(rid) {}
    void process(Simulator &sim) override;
};

// The main Discrete Event Simulation Engine
class Simulator
{
public:
    Config config;
    long long time_now = 0;
    long long last_valid_time = 0;

    vector<User> users;
    vector<Core> cores;

    int active_threads = 0;
    queue<int> thread_wait_queue;
    queue<int> global_ready_queue; // Global Round Robin Ready Queue
    unordered_map<int, shared_ptr<Request>> requests;
    int next_req_id = 1;

    mt19937 rng;
    uniform_int_distribution<long long> think_dist;
    uniform_int_distribution<long long> timeout_dist;

    class EventComparator
    {
    public:
        bool operator()(const Event *a, const Event *b) const
        {
            return a->time > b->time;
        }
    };
    priority_queue<Event *, vector<Event *>, EventComparator> events;

    // Global Metrics
    long long good_completions = 0;
    long long bad_completions = 0;
    long long timeouts_occurred = 0;
    long long sum_response_time = 0;
    long long sum_sq_response_time = 0;
    bool warmup_done = true;

    Simulator(const Config &c, int seed, int current_num_users) : config(c), rng(seed),
                                                                  think_dist(c.think_min, c.think_max),
                                                                  timeout_dist(c.timeout_min, c.timeout_max)
    {

        users.resize(current_num_users);
        for (int i = 0; i < current_num_users; ++i)
            users[i].id = i;

        cores.resize(config.num_cores);
        for (int i = 0; i < config.num_cores; ++i)
            cores[i].id = i;
    }

    ~Simulator()
    {
        while (!events.empty())
        {
            delete events.top();
            events.pop();
        }
    }

    // Helper to abstract PRNG for service time distribution
    long long gen_service_time()
    {
        if (config.service_dist == ServiceDist::CONSTANT)
            return config.service_param1;
        if (config.service_dist == ServiceDist::UNIFORM)
        {
            uniform_int_distribution<long long> d(config.service_param1, config.service_param2);
            return static_cast<long long>(d(rng));
        }
        exponential_distribution<double> d(1.0 / config.service_param1);
        return static_cast<long long>(d(rng));
    }

    // Find an idle core. Returns -1 if all are busy.
    int get_idle_core()
    {
        for (int i = 0; i < config.num_cores; ++i)
        {
            if (cores[i].idle)
                return i;
        }
        return -1;
    }

    void update_core_busy(int c_id, bool new_idle)
    {
        if (cores[c_id].idle == new_idle)
            return;
        if (!new_idle)
        { // Idle -> Busy
            cores[c_id].last_busy_start = time_now;
        }
        else
        { // Busy -> Idle
            if (warmup_done)
            {
                cores[c_id].busy_time += (time_now - cores[c_id].last_busy_start);
            }
        }
        cores[c_id].idle = new_idle;
    }

    // Start running a thread on cpu hardware if any core is free and queue not empty.
    void schedule_core()
    {
        while (!global_ready_queue.empty())
        {
            int c_id = get_idle_core();
            if (c_id == -1)
                break; // No idle cores available

            int req_id = global_ready_queue.front();
            global_ready_queue.pop();

            update_core_busy(c_id, false);
            cores[c_id].current_req_id = req_id;

            if (requests.find(req_id) != requests.end())
            {
                requests[req_id]->core_id = c_id;
                requests[req_id]->total_cs_time += config.context_switch;
            }
            events.push(new ContextSwitchEndEvent(time_now + config.context_switch, req_id, c_id));
        }
    }

    // --- Event Handlers ---

    void handle_think_end(int user_id)
    {
        users[user_id].requests_made++;
        int req_id = next_req_id++;
        long long service_time = gen_service_time();

        long long timeout_t = timeout_dist(rng);

        auto req = make_shared<Request>();
        req->id = req_id;
        req->user_id = user_id;
        req->arrival_time = time_now;
        req->service_time = service_time;
        req->remaining_time = service_time;
        req->timeout_time = time_now + timeout_t;

        // Load Shedding: Check if system queues are full
        if (global_ready_queue.size() + thread_wait_queue.size() >= static_cast<size_t>(config.max_queue_size))
        {
            timeouts_occurred++; // Request dropped instantly (503 Service Unavailable)
            users[user_id].waiting = false;
            // Only retry or schedule next if under request limit
            if (users[user_id].requests_made < config.num_requests_per_user)
            {
                events.push(new ThinkEndEvent(time_now + think_dist(rng), user_id));
            }
            return;
        }

        requests[req_id] = req;

        users[user_id].current_req_id = req_id;
        users[user_id].waiting = true;

        events.push(new TimeoutEvent(req->timeout_time, req_id));

        if (active_threads < config.max_threads)
        {
            // Allocate thread to handle request
            active_threads++;
            global_ready_queue.push(req_id);
            schedule_core();
        }
        else
        {
            // Wait until a thread drops
            thread_wait_queue.push(req_id);
        }
    }

    void handle_cs_end(int req_id, int core_id)
    {
        if (requests.find(req_id) == requests.end())
            return;
        auto req = requests[req_id];
        long long burst = min(config.quantum, req->remaining_time);

        if (burst >= req->remaining_time - 0)
        {
            events.push(new ServiceEndEvent(time_now + burst, req_id, core_id));
        }
        else
        {
            events.push(new QuantumEndEvent(time_now + burst, req_id, core_id));
        }
    }

    void handle_quantum_end(int req_id, int core_id)
    {
        if (requests.find(req_id) == requests.end())
            return;
        auto req = requests[req_id];
        req->remaining_time -= config.quantum;
        if (req->remaining_time < 0)
            req->remaining_time = 0;

        // Put back in global core queue
        global_ready_queue.push(req_id);
        update_core_busy(core_id, true);
        cores[core_id].current_req_id = -1;

        schedule_core();
    }

    void handle_service_end(int req_id, int core_id)
    {
        if (requests.find(req_id) == requests.end())
            return;
        auto req = requests[req_id];
        req->remaining_time = 0;
        req->completed = true;

        if (warmup_done)
        {
            // Check metric category
            if (!req->timed_out)
            {
                good_completions++;
                long long resp_time = (time_now - req->arrival_time) - req->total_cs_time;
                sum_response_time += resp_time;
                sum_sq_response_time += resp_time * resp_time;
            }
            else
            {
                bad_completions++;
            }
        }

        // Let the client react if hasn't already dropped this request early due to a timeout.
        if (!req->timed_out)
        {
            int uid = req->user_id;
            if (users[uid].waiting && users[uid].current_req_id == req_id)
            {
                users[uid].waiting = false;
                if (users[uid].requests_made < config.num_requests_per_user)
                {
                    events.push(new ThinkEndEvent(time_now + think_dist(rng), uid));
                }
            }
        }

        update_core_busy(core_id, true);
        cores[core_id].current_req_id = -1;
        active_threads--;

        // Start waiting requests on thread pool
        if (!thread_wait_queue.empty())
        {
            int next_req = thread_wait_queue.front();
            thread_wait_queue.pop();
            active_threads++;
            global_ready_queue.push(next_req);
        }

        // Look for next job on any available core
        schedule_core();

        // Cleanup memory state to avoid simulated memory leaks
        if (time_now >= req->timeout_time)
        {
            requests.erase(req_id);
        }
    }

    void handle_timeout(int req_id)
    {
        if (requests.find(req_id) == requests.end())
            return;
        auto req = requests[req_id];

        if (!req->completed)
        {
            req->timed_out = true;
            timeouts_occurred++; // Request dropped equivalent. User gets bored and retries.

            int uid = req->user_id;
            if (users[uid].waiting && users[uid].current_req_id == req_id)
            {
                users[uid].waiting = false;
                if (users[uid].requests_made < config.num_requests_per_user)
                {
                    events.push(new ThinkEndEvent(time_now + think_dist(rng), uid)); // Queue next request
                }
            }
        }

        if (req->completed)
        {
            requests.erase(req_id);
        }
    }

    // Core engine loop
    void run(int num_users, bool trace = false, std::ostream &trace_out = std::cout)
    {
        // Init clients
        for (int i = 0; i < num_users; ++i)
        {
            events.push(new ThinkEndEvent(think_dist(rng), i));
        }

        long long event_count = 0;
        while (!events.empty())
        {
            Event *ev = events.top();
            events.pop();

            time_now = ev->time;

            bool meaningful = false;
            if (ev->name != "Timeout")
            {
                meaningful = true;
            }
            else
            {
                TimeoutEvent *te = static_cast<TimeoutEvent *>(ev);
                if (requests.find(te->req_id) != requests.end() && !requests[te->req_id]->completed)
                {
                    meaningful = true;
                }
            }
            if (meaningful)
            {
                last_valid_time = time_now;
            }

            // Console output traces
            if (trace)
            {
                if (find(config.trace_options.begin(), config.trace_options.end(), ev->name) != config.trace_options.end())
                {
                    string info = "";
                    if (ev->name == "ThinkEnd")
                    {
                        info = " [Req " + to_string(next_req_id) + " | User " + to_string(static_cast<ThinkEndEvent *>(ev)->user_id) + "]";
                    }
                    else if (ev->name == "CS_End")
                    {
                        int r_id = static_cast<ContextSwitchEndEvent *>(ev)->req_id;
                        int u_id = (requests.find(r_id) != requests.end()) ? requests[r_id]->user_id : -1;
                        info = " [Req " + to_string(r_id) + " | User " + to_string(u_id) + " | Core " + to_string(static_cast<ContextSwitchEndEvent *>(ev)->core_id) + "]";
                    }
                    else if (ev->name == "ServiceEnd")
                    {
                        int r_id = static_cast<ServiceEndEvent *>(ev)->req_id;
                        int u_id = (requests.find(r_id) != requests.end()) ? requests[r_id]->user_id : -1;
                        info = " [Req " + to_string(r_id) + " | User " + to_string(u_id) + " | Core " + to_string(static_cast<ServiceEndEvent *>(ev)->core_id) + "]";
                    }
                    else if (ev->name == "QuantumEnd")
                    {
                        int r_id = static_cast<QuantumEndEvent *>(ev)->req_id;
                        int u_id = (requests.find(r_id) != requests.end()) ? requests[r_id]->user_id : -1;
                        info = " [Req " + to_string(r_id) + " | User " + to_string(u_id) + " | Core " + to_string(static_cast<QuantumEndEvent *>(ev)->core_id) + "]";
                    }
                    else if (ev->name == "Timeout")
                    {
                        int r_id = static_cast<TimeoutEvent *>(ev)->req_id;
                        int u_id = (requests.find(r_id) != requests.end()) ? requests[r_id]->user_id : -1;
                        info = " [Req " + to_string(r_id) + " | User " + to_string(u_id) + "]";
                    }

                    trace_out << "[TRACE]" << info << " Time: " << fixed << setprecision(4) << time_now
                              << " Event: " << ev->name;

                    if (ev->name == "ThinkEnd")
                    {
                        trace_out << " (Request Arrival)";
                    }
                    else if (ev->name == "ServiceEnd" || ev->name == "Timeout")
                    {
                        trace_out << " (Request Departure)";
                    }
                    trace_out << "\n";
                }
            }
            event_count++;
            ev->process(*this);
            delete ev;
        }

        // Finalize state accumulators
        for (int i = 0; i < config.num_cores; ++i)
        {
            if (!cores[i].idle)
            {
                cores[i].busy_time += (last_valid_time - cores[i].last_busy_start);
            }
        }
    }
};

// Dispatch Event Methods
void ThinkEndEvent::process(Simulator &sim) { sim.handle_think_end(user_id); }
void ContextSwitchEndEvent::process(Simulator &sim) { sim.handle_cs_end(req_id, core_id); }
void ServiceEndEvent::process(Simulator &sim) { sim.handle_service_end(req_id, core_id); }
void QuantumEndEvent::process(Simulator &sim) { sim.handle_quantum_end(req_id, core_id); }
void TimeoutEvent::process(Simulator &sim) { sim.handle_timeout(req_id); }

void load_json_config(Config &config, const string &file_path)
{
    ifstream file(file_path);
    if (!file.is_open())
    {
        cerr << "Config file " << file_path << " not found!\n";
        return;
    }

    json j;
    try
    {
        file >> j;
    }
    catch (json::parse_error &e)
    {
        cerr << "JSON parse error: " << e.what() << "\n";
        return;
    }

    if (j.contains("user_counts") && j["user_counts"].is_array())
    {
        config.user_counts.clear();
        for (auto &item : j["user_counts"])
        {
            config.user_counts.push_back(item.get<int>());
        }
    }

    if (j.contains("num_cores"))
        config.num_cores = j["num_cores"];
    if (j.contains("max_threads"))
        config.max_threads = j["max_threads"];
    if (j.contains("context_switch"))
        config.context_switch = j["context_switch"];
    if (j.contains("quantum"))
        config.quantum = j["quantum"];
    if (j.contains("max_queue_size"))
        config.max_queue_size = j["max_queue_size"];
    if (j.contains("think_min"))
        config.think_min = j["think_min"];
    if (j.contains("think_max"))
        config.think_max = j["think_max"];
    if (j.contains("timeout_min"))
        config.timeout_min = j["timeout_min"];
    if (j.contains("timeout_max"))
        config.timeout_max = j["timeout_max"];
    if (j.contains("timeout_request_retry"))
        config.timeout_request_retry = j["timeout_request_retry"];
    if (j.contains("num_requests_per_user"))
        config.num_requests_per_user = j["num_requests_per_user"];
    if (j.contains("num_runs"))
        config.num_runs = j["num_runs"];

    if (j.contains("trace_options") && j["trace_options"].is_array())
    {
        config.trace_options.clear();
        for (auto &item : j["trace_options"])
        {
            string opt = item.get<string>();
            if (opt == "think")
                config.trace_options.push_back("ThinkEnd");
            else if (opt == "context-switch")
                config.trace_options.push_back("CS_End");
            else if (opt == "service")
                config.trace_options.push_back("ServiceEnd");
            else if (opt == "quantum")
                config.trace_options.push_back("QuantumEnd");
            else if (opt == "timeout")
                config.trace_options.push_back("Timeout");
            else
                config.trace_options.push_back(opt);
        }
    }

    if (j.contains("service_dist"))
    {
        string dist_str = j["service_dist"];
        if (dist_str == "constant")
            config.service_dist = ServiceDist::CONSTANT;
        else if (dist_str == "uniform")
            config.service_dist = ServiceDist::UNIFORM;
        else if (dist_str == "exponential")
            config.service_dist = ServiceDist::EXPONENTIAL;
    }

    if (j.contains("service_param1"))
        config.service_param1 = j["service_param1"];
    if (j.contains("service_param2"))
        config.service_param2 = j["service_param2"];
}

int main(int argc, char *argv[])
{
    string config_file = "configs/baseline.json";
    if (argc > 1)
    {
        config_file = argv[1];
    }

    string config_name = config_file;
    size_t slash = config_name.find_last_of('/');
    if (slash != string::npos)
        config_name = config_name.substr(slash + 1);
    size_t dot = config_name.find_last_of('.');
    if (dot != string::npos)
        config_name = config_name.substr(0, dot);

    string out_file = config_name + "/results.csv";

    ofstream out(out_file);
    out << "num_users,avg_resp,resp_ci,goodput,badput,throughput,drop_rate,core_util\n";

    Config base_config;
    base_config.user_counts = {10, 50, 100, 200, 300, 500, 1000};
    load_json_config(base_config, config_file);

    int num_runs = base_config.num_runs; // Statistical Multi-runs for confidence intervals

    cout << "Starting Distributed Event Web Simulation Experiments for config [" << config_name << "]...\n";
    for (int u : base_config.user_counts)
    {
        high_prec_float total_goodput = 0, total_badput = 0, total_drop = 0, total_util = 0;
        vector<high_prec_float> resp_times;

        for (int run = 0; run < num_runs; ++run)
        {
            Config c = base_config; // Pass the fully baked instance down

            // Random Seed altered per run to induce true Independent observations
            Simulator sim(c, 42 + run, u);

            // Show all event traces for the config currently being processed
            bool enable_trace = true;
            ofstream t_out;
            if (enable_trace)
            {
                string trace_file = config_name + "/trace_u" + to_string(u) + "_run" + to_string(run + 1) + ".txt";
                t_out.open(trace_file);

                t_out << "================= EVENT TRACES (Config: " << config_name << " | Users: " << u << " | Run: " << run + 1 << ") =================\n";
            }

            if (enable_trace && t_out.is_open())
            {
                sim.run(u, enable_trace, t_out);
                t_out << "======================================================================\n\n";
                t_out.close();
                if (run == 0)
                { // Just to avoid spamming the console too much, notify context
                    cout << "[Notice] Traces for " << u << " users saved to: " << config_name << "/trace_u" << to_string(u) << "_run" << to_string(run + 1) << ".txt\n";
                }
            }
            else
            {
                sim.run(u, false);
            }

            high_prec_float obs_time_sec = static_cast<high_prec_float>(sim.last_valid_time) / 1000;
            if (obs_time_sec <= 0)
                continue;

            total_goodput += sim.good_completions / obs_time_sec;
            total_badput += sim.bad_completions / obs_time_sec;
            total_drop += sim.timeouts_occurred / obs_time_sec;

            high_prec_float util = 0;
            for (auto &core : sim.cores)
                util += core.busy_time / (sim.last_valid_time > 0 ? static_cast<high_prec_float>(sim.last_valid_time) : 1.0);
            total_util += util / c.num_cores;

            if (sim.good_completions > 0)
            {
                resp_times.push_back(static_cast<high_prec_float>(sim.sum_response_time) / sim.good_completions);
            }
        }

        total_goodput /= num_runs;
        total_badput /= num_runs;
        total_drop /= num_runs;
        total_util /= num_runs;

        string avg_resp_str = "NaN";
        string ci_str = "NaN";

        high_prec_float avg_resp = 0, stdDev = 0, ci = 0;
        if (resp_times.size() > 1)
        {
            for (high_prec_float r : resp_times)
                avg_resp += r;
            avg_resp /= resp_times.size();
            for (high_prec_float r : resp_times)
                stdDev += (r - avg_resp) * (r - avg_resp);
            stdDev = boost::multiprecision::sqrt(stdDev / (resp_times.size() - 1));
            // 95% CI student t distribution approximation for small n logic (n=5 -> 2.776):
            ci = high_prec_float("2.776") * (stdDev / boost::multiprecision::sqrt(static_cast<high_prec_float>(resp_times.size())));
            avg_resp_str = avg_resp.str(3, ios_base::fixed);
            ci_str = ci.str(3, ios_base::fixed);
        }
        else if (resp_times.size() == 1)
        {
            avg_resp = resp_times[0];
            ci = 0;
            avg_resp_str = avg_resp.str(3, ios_base::fixed);
            ci_str = ci.str(3, ios_base::fixed);
        }

        out << u << "," << avg_resp_str << "," << ci_str << "," << total_goodput << ","
            << total_badput << "," << (total_goodput + total_badput) << "," << total_drop << "," << total_util << "\n";

        if (resp_times.empty())
        {
            cout << "Users: " << setw(4) << u << " | Avg Response: NaN (+/-NaN) | Goodput: " << fixed << setprecision(3) << total_goodput << " req/s\n";
        }
        else
        {
            cout << "Users: " << setw(4) << u << " | Avg Response: " << fixed << setprecision(3) << avg_resp << "ms (+/-" << ci << ") | Goodput: " << total_goodput << " req/s\n";
        }
    }

    out.close();
    cout << "\nExperiment logs saved successfully to '" << out_file << "'. Post-process by using 'make plot'.\n";
    return 0;
}
