---
title: "Discrete Event Simulation Analysis of a Web Application"
author: "[Name 1] & [Name 2]"
date: "March 10, 2026"
---

## 1. System Assumptions and Design
- **Architecture**: Simulated a Multi-Core Server Node (4 cores standard) bound to a Thread-Per-Task web server architecture using Discrete Events.
- **Affinity**: CPU Thread-to-core affinity was heavily enforced. Upon Thread assignment, the Thread operates within that specific core's Round-Robin queue.
- **Worker Limits**: Evaluated Thread queuing behaviour by bounding the server Max Active Threads (Bounded to limit Context-Switch thrashing).
- **Client Topology**: A Closed-loop model. Clients wait for standard Responses prior to "Thinking", unless Request Timeouts force them to abort, fail, and re-schedule.
- **Workloads Constraints**: Execution distributions implemented as standard Exponentials, with minimum bounds constraints on User-Timeout limits and heavy-tailed LogNormal Think-Times avoiding 0-bound artifacts.

## 2. Simulation Classes & Code Highlights
The C++ environment relies heavily on a standard Object-Oriented DES paradigm:
- **Simulator Framework**: An underlying Event Priority Queue sorts and pops system `Event` sub-classes based on simulated timestamps. E.g `ContextSwitchEndEvent`, `QuantumEndEvent`, and core CPU bounds loops.
- **Thread Scheduling**: A simulated `queue<int> ready_queue` bounds every object `Core`. When threads reach their CPU `quantum` allowance without completion, they re-enter the queue triggering forced context switches mapped perfectly to `active_time`.
- **Garbage Collection Optimization**: Rather than deleting request objects constantly, the DES engine abstracts request structs using smart pointers, erasing them entirely upon joint fulfillment of BOTH `completing` and standard `timeout_time` bounding periods to negate memory leaks safely.

## 3. Formulating Our Analysis (Questions Addressed)
- **Question 1**: How severely does average user response time degrade when Thread caps are hit under scaling concurrent users?
- **Question 2**: At exactly what threshold does Goodput diverge from Badput, representing server collapse under pure contextual-thrashing workload timeouts?
- **Question 3**: How quickly does Core CPU Utilization reach the 100% boundary? 

## 4. Methodologies & Warming Constraints
- **Multi-Run Approach**: Plotted results stem from Aggregated means bounded by Multiple Independent Replications across independent random seeds (e.g., Run count = 5 per User boundary block).
- **Confidence Intervalls**: Formulated True standard Confidence Intervals evaluating `Variance / N` mapping for our Response Time distribution charts. 
- **Warmup Phase Bounds**: Standardized a simulation `Warmup Time` interval constraint (i.e Ignore initial 500 secs), strictly forcing the system out of starting-origin transient queues to accurately portray loaded stationary behaviour prior to measurement collection.

## 5. Results & Validation Graphs
*(Instructors/Users: Embed `avg_response_time.png` here)*
- The Average Response time climbs aggressively as queue-delays eclipse the exponential execution boundaries. The 95% Confidence Intervals mapped to the error bounds heavily scale denoting increased noise as maximum thrashing sets in.

*(Embed `throughput.png` here)*
- Goodput maintains solid consistency before breaking off slightly past peak thresholds where Client Request-Timeouts cause "Badput" artifacts to cascade the system outly. 

*(Embed `drop_rate.png` and `core_utilization.png` here)*
- Drop bounds perfectly scale linearly when CPU utilization peaks permanently to 100%. CPU becomes permanently busy strictly allocating thrashing intervals over thread processing limits.
