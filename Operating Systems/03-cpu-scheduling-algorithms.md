# 03. CPU Scheduling Algorithms

> Based on LEC-12, LEC-13 and LEC-14 of [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), Section 4 and selected interview questions of [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP Chapters 7–10: [CPU Scheduling](./Resources/ostep/cpu-sched.pdf), [MLFQ](./Resources/ostep/cpu-sched-mlfq.pdf), [Lottery Scheduling](./Resources/ostep/cpu-sched-lottery.pdf), and [Multiprocessor Scheduling](./Resources/ostep/cpu-sched-multi.pdf).

> **Interview TL;DR:** CPU scheduling chooses which ready process runs next. FCFS is simple but can create the convoy effect; SJF minimizes average waiting/turnaround when all jobs arrive together and their lengths are known, while SRTF adds preemption for staggered arrivals. Those shortest-job policies need burst estimates and can delay long jobs. Round Robin uses time slices for quick first response, at a context-switch cost. Priority scheduling and fixed multilevel queues can starve low-priority work; aging and MLFQ boosts help, while MLFQ learns from CPU/I/O behavior and charges a job’s full allotment even across repeated I/O. Lottery/stride and Linux CFS aim at proportional CPU fairness. With multiple CPUs, cache affinity, queue-lock contention, load balance and work stealing become key concerns. There is no universal “best” algorithm: optimize for the workload and metric that matter.

---

## 1. What CPU scheduling decides

A process alternates between **CPU bursts** (instructions execute) and **I/O bursts** (the process waits for a disk, network, keyboard, or another event). Think of a cook preparing several orders: one order needs chopping (CPU), then waits for an oven (I/O); while it bakes, the cook can prepare another order. An operating system does the same kind of overlap: when one process cannot use the CPU, another ready process can.

The **ready queue** holds processes that could run now but are waiting for a CPU. A **CPU scheduler** (short-term scheduler) chooses one of them whenever a CPU becomes available or policy says the current process should yield. Multiprogramming keeps useful work available while another process waits; time sharing also switches often enough to make an interactive machine feel responsive.

### 1.1 Preemptive and non-preemptive scheduling

With **non-preemptive scheduling**, once dispatched, a process keeps the CPU until it terminates or blocks voluntarily (usually for I/O). With **preemptive scheduling**, the OS can interrupt a running process and put it back in the ready queue—for example, when its time slice expires or a more urgent process arrives. Preemption needs machinery such as a timer interrupt and a context switch; it improves responsiveness and control, but adds switching overhead and synchronization complexity.

The scheduler may need to make a decision at four state changes:

| Event | State transition | Typical scheduling choice |
|---|---|---|
| Process requests I/O or waits for an event | Running → Waiting | Current process leaves the CPU; pick a ready process. |
| Timer expires or OS preempts it | Running → Ready | It remains runnable; choose among it and other ready work. |
| I/O/event completes | Waiting → Ready | The process joins the ready queue; a priority policy may preempt the current process. |
| Process finishes | Running → Terminated | Its CPU is free; dispatch another ready process. |

Non-preemptive policies make their meaningful choice when a running process blocks or exits. Preemptive policies can also reconsider at timer interrupts and when a process becomes ready.

### 1.2 Dispatcher and context-switch cost

The **dispatcher** hands the CPU to the process selected by the scheduler. It performs the low-level handoff: save the outgoing process’s CPU state, restore the incoming process’s state, switch to the correct execution mode/address space as needed, and resume at the saved instruction. The time spent doing that is **dispatch latency**. The scheduler is the policy (“who next?”); the dispatcher is the mechanism (“make that switch happen”).

> ⚠️ **Trap:** A context switch is not free useful work. If switches happen too often, CPU time is spent saving and restoring state instead of running applications.

---

## 2. Scheduling metrics: define the clock before doing arithmetic

For each process, record the following times. Use one consistent unit (for example, milliseconds), and count only CPU demand in **burst time** for the single-burst examples below.

| Symbol | Name | Exact meaning |
|---|---|---|
| **AT** | Arrival time | Time the process becomes ready and enters the ready queue. |
| **BT** | Burst time | Total CPU time the process needs for the modeled CPU burst. |
| **CT** | Completion time | Time the process finishes. |
| **TAT** | Turnaround time | Total time in the system from ready arrival to completion: `TAT = CT − AT`. Includes both CPU execution and time waiting for CPU. |
| **WT** | Waiting time | Total time spent ready but not running. For one CPU burst: `WT = TAT − BT`. |
| **RT** | Response time | Time from arrival until the process first gets CPU: `RT = First Run − AT`. Later waits do not add to response time. |

For example, if a process arrives at `AT=3`, first runs at `t=8`, needs `BT=4`, and completes at `CT=12`, then `RT=8−3=5`, `TAT=12−3=9`, and `WT=9−4=5`. It got four CPU units and spent five ready-queue units waiting.

Two system-wide measures are also common:

- **Throughput** = number of completed processes / elapsed time. It measures completion rate, not how quickly one particular process responds.
- **CPU utilization** = time the CPU is doing useful process execution / total observed time × 100%. An idle CPU lowers utilization; context-switch overhead is not useful process execution.

> ⚠️ **Trap:** Some notes define turnaround as “since first entering ready state.” With a single arrival, that equals `CT−AT`. If a process blocks for I/O and later returns to ready, total turnaround still spans the entire interval; waiting time must count all ready-queue periods, not its I/O-blocked time. The shortcut `WT=TAT−BT` assumes the modeled burst is the process’s total CPU demand and excludes I/O time.

### 2.1 The central tension: turnaround vs response

**Turnaround time** asks, “How long until this job is completely done?” **Response time** asks, “How long until it gets its first chance to make progress?” A scheduler can favor a short job and improve average completion times, but then a long job (or a later-arriving job) may wait a long time before its first run. Round Robin gives each ready job an early slice, which is good for response, but repeatedly interrupting jobs can delay completion and consume switch overhead.

This is a real policy trade-off, not an arithmetic trick. Batch systems often value throughput and turnaround; interactive systems care strongly about first response; shared systems also need fairness so a job does not wait indefinitely.

---

## 3. The single-CPU algorithms

In each example, a bar segment `[start, end)` means the process owns the CPU during that interval. A vertical boundary at time `t` is where a dispatch, preemption, or completion happens. Unless stated otherwise, switching cost is ignored so the scheduling policy is easy to see.

### 3.1 FCFS / FIFO: First-Come, First-Served

FCFS runs processes in ready-queue arrival order. It is non-preemptive: a process that starts a CPU burst runs to completion or until it blocks. Imagine one line at a shop with one cashier. It is fair by arrival order and easy to implement, but one huge purchase holds up everyone behind it.

#### Worked example: the convoy effect

All processes arrive at `t=0`; their queue order is P1, P2, P3.

| Process | AT | BT | Start | CT | TAT = CT−AT | WT = TAT−BT | RT |
|---|---:|---:|---:|---:|---:|---:|---:|
| P1 | 0 | 10 | 0 | 10 | 10 | 0 | 0 |
| P2 | 0 | 2 | 10 | 12 | 12 | 10 | 10 |
| P3 | 0 | 1 | 12 | 13 | 13 | 12 | 12 |
| **Average** |  |  |  |  | **11.67** | **7.33** | **7.33** |

```text
Time  0          10    12  13
      |---- P1 ----| P2 |P3|
```

P2 needs only two CPU units and P3 only one, yet both wait behind P1’s ten-unit burst. That pile-up of short jobs behind a long resource user is the **convoy effect**. It can also hurt overall resource use: processes may reach I/O in a clump and then leave the CPU idle while all await that device.

> ⚠️ **Trap:** FCFS is not automatically “fair” in every useful sense. It respects arrival order, but it can give very poor response time to a short job that arrives behind a long one.

### 3.2 SJF: Shortest Job First (non-preemptive)

SJF chooses the ready process with the smallest next CPU burst, then lets it run until it blocks or finishes. If all jobs arrive together, all burst lengths are known, and the goal is average waiting (equivalently average turnaround), shortest-first is optimal: placing a short job earlier saves its wait, while placing it after a long job adds that long delay to its wait.

#### Worked example: all jobs arrive together

All arrive at `t=0`; burst lengths are known. SJF order is P3 (1), P2 (2), P1 (10). FCFS order is shown for comparison.

| Process | BT | FCFS WT | FCFS TAT | SJF start | SJF WT | SJF CT/TAT |
|---|---:|---:|---:|---:|---:|---:|
| P1 | 10 | 0 | 10 | 3 | 3 | 13 |
| P2 | 2 | 10 | 12 | 1 | 1 | 3 |
| P3 | 1 | 12 | 13 | 0 | 0 | 1 |
| **Average** |  | **7.33** | **11.67** |  | **1.33** | **5.67** |

```text
SJF:  0  1    3                       13
      |P3| P2 |--------- P1 ----------|
```

Because `AT=0` for every process, `CT=TAT` and the listed SJF wait is start time. SJF improves both average waiting and average turnaround in this case.

**The hard part is knowing a future burst.** In a general system, the scheduler cannot ask a process how much CPU it will need before its next I/O or completion. It can estimate from past bursts using exponential averaging:

`τ(n+1) = α · t(n) + (1−α) · τ(n)`

Here `t(n)` is the most recent actual CPU burst, `τ(n)` is its prior estimate, and `0≤α≤1` controls how much recent history matters. If `α` is near 1, the latest burst dominates; if near 0, older history persists. This predicts, it does not reveal, the true future.

Non-preemptive SJF also cannot interrupt a long process already running. A short job arriving one moment later still waits. Repeated short arrivals can starve a long job. SJF is thus an ideal benchmark under its assumptions, not a universally implementable answer.

> ⚠️ **Trap:** SJF’s optimality claim depends on the assumptions: known CPU burst lengths, all jobs available together, one CPU, and minimizing average waiting/turnaround. It does not mean SJF is always best for response time or fairness.

### 3.3 SRTF / STCF: Shortest Remaining Time First

**Shortest Remaining Time First (SRTF)**, also called **Shortest Time-to-Completion First (STCF)** or preemptive SJF, always runs the ready process with the least remaining CPU time. When a new process arrives, the scheduler compares its burst with the running process’s remaining time; the current process may be preempted.

#### Worked example: staggered arrival, preemption

| Process | AT | BT |
|---|---:|---:|
| P1 | 0 | 8 |
| P2 | 1 | 4 |
| P3 | 2 | 2 |

At `t=0`, P1 starts. At `t=1`, P2 arrives: P1 has 7 left and P2 needs 4, so P2 preempts P1. At `t=2`, P3 arrives: P2 has 3 units left while P3 needs 2; since `2 < 3`, P3 preempts P2. P3 finishes at 4, P2 resumes and finishes at 7, then P1 finishes at 14.

| Process | First run | CT | TAT = CT−AT | WT = TAT−BT | RT |
|---|---:|---:|---:|---:|---:|
| P1 | 0 | 14 | 14 | 6 | 0 |
| P2 | 1 | 7 | 6 | 2 | 0 |
| P3 | 2 | 4 | 2 | 0 | 0 |
| **Average** |  |  | **7.33** | **2.67** | **0** |

```text
Time  0  1     2    4       7              14
      |P1| P2  |P3 |  P2   |------ P1 -----|
         P2 arrives  P3 arrives
```

The waiting-time identity checks out for each process, and the response time is zero for each because it ran immediately upon arrival (at the event boundaries). SRTF handles staggered arrivals better than non-preemptive SJF because it can reconsider its choice. It still relies on burst estimates and may repeatedly defer long remaining jobs when short work keeps arriving.

> ⚠️ **Trap:** Compare **remaining** time, not original burst time. At `t=2`, P2 has three units left; P3 has two, so P3 wins.

### 3.4 Priority scheduling: importance before length

Each ready process has a priority, and the scheduler chooses the highest-priority process. Priority may encode urgency, class of service, or system importance. The numerical convention varies: some systems use a smaller number for higher priority, others the reverse. State the convention before solving an example. SJF can be viewed as a special priority rule where shorter predicted bursts get higher priority.

In **non-preemptive priority scheduling**, a newly arrived higher-priority job waits for the current burst to end. In **preemptive priority scheduling**, it can interrupt the running lower-priority process. In both, a steady supply of high-priority jobs can make a low-priority process wait indefinitely: **starvation**.

#### Worked example: higher number means higher priority

Assume larger number = higher priority; ties use FCFS. P1, P2, P3 arrive at 0, 1, 2 respectively.

| Process | AT | BT | Priority |
|---|---:|---:|---:|
| P1 | 0 | 6 | 1 |
| P2 | 1 | 3 | 3 |
| P3 | 2 | 2 | 2 |

Non-preemptive: P1 runs to 6; then P2 (priority 3) runs to 9; then P3 to 11. Preemptive: P1 runs from 0–1, P2 arrives and preempts; at 2, P3 arrives but P2 still has 2 left and priority 3, so P2 finishes at 4; then P3 runs to 6; then P1 finishes at 11.

| Policy | Gantt chart | P1 (CT/TAT/WT) | P2 (CT/TAT/WT) | P3 (CT/TAT/WT) | Avg WT |
|---|---|---|---|---|---:|
| Non-preemptive | `0 P1 6 P2 9 P3 11` | 6 / 6 / 0 | 9 / 8 / 5 | 11 / 9 / 7 | 4.00 |
| Preemptive | `0 P1 1 P2 4 P3 6 P1 11` | 11 / 11 / 5 | 4 / 3 / 0 | 6 / 4 / 2 | 2.33 |

**Aging** reduces starvation by gradually raising the effective priority of a process the longer it waits. For example, promote one level every 15 minutes, or increase a numeric priority at a controlled rate. Aging guarantees progress only if the policy and arrival workload actually let aged jobs compete; it should be bounded and designed so priorities do not change unpredictably.

#### Priority inversion: when a high-priority task waits on a low-priority lock holder

Suppose low-priority L acquires a mutex, then high-priority H becomes ready and needs that mutex. H blocks until L releases it. If medium-priority M repeatedly preempts L, the low-priority lock holder cannot run to release the mutex, so H is indirectly delayed by M. That is **priority inversion**: the effective ordering is the reverse of what priority alone suggests.

A well-known real-time illustration occurred on the Mars Pathfinder mission: a low-priority task held a shared resource needed by a higher-priority task, while medium-priority work interfered; watchdog resets exposed the issue. **Priority inheritance** addresses this pattern: while L holds a lock needed by H, L temporarily inherits H’s priority so it can run and release the lock; afterward L returns to its base priority. This bounds the inversion in common mutex protocols, though it does not make every locking design safe automatically.

> ⚠️ **Trap:** Aging and priority inheritance solve different problems. Aging helps a ready process that has waited too long. Inheritance helps a lock holder whose resource is blocking a higher-priority process.

### 3.5 Round Robin (RR): rotate after a quantum

Round Robin is FCFS with preemption: each ready process runs for up to a fixed **time quantum** `q`, then goes to the back of its priority/equal-priority queue if it still has work. A timer interrupt lets the OS enforce the slice. RR is designed to make each runnable process get an early opportunity, which is useful for time-sharing and interactive response.

#### Worked example: `q = 2`

All processes arrive at 0; use the FCFS order P1 (5), P2 (3), P3 (1). When a slice ends, an unfinished process joins the queue tail.

```text
Time  0    2    4   5    7    8  9
      | P1 | P2 |P3 | P1 | P2 |P1|
```

The queue walk is: P1 uses 2 and has 3 left; P2 uses 2 and has 1 left; P3 uses 1 and finishes; P1 uses 2 and has 1 left; P2 uses 1 and finishes; P1 uses its last unit and finishes.

| Process | AT | BT | First run | CT | TAT | WT = TAT−BT | RT |
|---|---:|---:|---:|---:|---:|---:|---:|
| P1 | 0 | 5 | 0 | 9 | 9 | 4 | 0 |
| P2 | 0 | 3 | 2 | 8 | 8 | 5 | 2 |
| P3 | 0 | 1 | 4 | 5 | 5 | 4 | 4 |
| **Average** |  |  |  |  | **7.33** | **4.33** | **2.00** |

The quantum sets a trade-off. If `q` is extremely small, jobs get quick first turns but timer interrupts and context switches become frequent; with switch cost `s`, the overhead fraction in a simple alternating run is roughly `s/(q+s)`. If `q` is very large relative to bursts, each job tends to finish before its slice ends, so RR behaves much like FCFS and later jobs wait longer for their first run. A practical quantum balances response against switching cost and workload needs.

> ⚠️ **Trap:** RR does not mean every process completes in equal time, and it does not automatically give equal wall-clock progress when jobs block for I/O. It gives a bounded CPU turn to ready peers in the same queue, assuming a finite set and functioning preemption.

---

## 4. Multiple ready queues: MLQ and MLFQ

### 4.1 MLQ: fixed membership, fixed category

A **Multi-Level Queue (MLQ)** divides the ready queue into categories such as system, interactive/foreground, and batch/background. A process is permanently assigned to one queue according to a property such as process type or priority. Each queue may use a different policy (for example, Round Robin for foreground work, FCFS for batch work), and queues themselves may be scheduled by fixed priority.

This is easy to reason about when categories are meaningful, but fixed priority has a sharp failure mode. If the top queue always has runnable jobs, a lower queue may never run. A background process can starve indefinitely even though it is correctly queued. Static membership also cannot easily adapt when a process changes from CPU-heavy work to interactive I/O-heavy work.

### 4.2 MLFQ: learn behavior from past CPU use

A **Multi-Level Feedback Queue (MLFQ)** also has priority queues, but processes can move between them. It tries to approximate SJF without knowing a job’s length in advance and still give interactive work a quick response. It begins by treating a new process as potentially short/interactive, then observes its behavior: long CPU use tends to move it down; yielding for I/O tends to keep it near the top. This is a prediction based on history, not certainty about the future.

A standard teaching version uses these **five rules**:

1. **Higher priority runs first.** If process A has higher priority than B, A runs and B waits.
2. **Equal priority uses Round Robin.** Processes sharing one level rotate through their time slices.
3. **New jobs enter at the highest priority.** The scheduler initially gives a process the benefit of the doubt and fast first service.
4. **Use the whole allotment at a level, then demote.** Once a process has consumed its CPU-time allotment for that queue, lower its priority. Count consumption across multiple CPU turns and I/O yields; do not reset the allotment just because the process temporarily blocks.
5. **Periodically boost all jobs to the top queue.** This prevents permanent starvation and lets a process that has changed behavior be evaluated as interactive again.

Example with three queues, Q2 highest, Q0 lowest, a 4 ms slice and a 8 ms allotment per level: a CPU-bound job arrives in Q2, consumes 4 ms on its first turn and 4 ms on a later turn, then moves to Q1. If it consumes Q1’s 8 ms, it moves to Q0. An I/O-oriented job that uses 1 ms then blocks stays high, because it did not consume the full allotment. If it repeatedly uses 3 ms, blocks, then uses 1 ms, the accounting still totals 4 ms; after its total reaches 8 ms, it is demoted. This closes the “game” where a job issues I/O just before its slice ends to retain top priority while consuming nearly all CPU.

The priority boost (rule 5) changes the long job’s position periodically; for boost period `S`, a job waiting in a lower queue returns to the top after at most about `S` time units, then competes there. The precise progress bound depends on how many jobs share the top queue and the queue’s quantum. `S` that is too large lets low-priority work wait longer; too-small boosts can erase useful distinctions and reduce interactive advantage. Queue count, slice sizes and allotments are workload-tuning choices.

> ⚠️ **Trap:** A process does not stay high-priority forever merely because it performs frequent I/O. Rule 4 must account for total CPU allotment at that level, even across multiple yields. Also, rule 5 is not “raise priority a tiny bit”; in the common OSTEP design it resets all jobs to the top queue.

| Property | MLQ | MLFQ |
|---|---|---|
| Queue assignment | Fixed for the process | Can change with observed behavior |
| Learns CPU vs I/O pattern | No | Yes, indirectly through use/yield history |
| Starvation risk | High under fixed higher-queue preference | Reduced by periodic boost; not removed by wishful naming alone |
| Best fit | Workloads with stable, known classes | Mixed/unknown workloads needing responsiveness and adaptation |

---

## 5. Proportional share and real-world schedulers

### 5.1 Lottery scheduling: tickets are shares

Lottery scheduling answers a different question from SJF or RR. Instead of “who finishes soonest?” it asks “what fraction of CPU should each process receive over time?” Give each process tickets proportional to its desired share. At each scheduling choice, draw a random ticket; its owner wins the next quantum. With 75 tickets for A and 25 for B, the long-run target is roughly 75% CPU for A and 25% for B.

The allocation is probabilistic: over a short interval, B may win fewer or more than one quarter of the slices; over many choices, the share tends to converge. Tickets can also be transferred temporarily (for example, a client lending its share to a server while the server handles its request). The hard policy question is how the system assigns ticket counts in the first place.

**Stride scheduling** is a deterministic counterpart. Give each process `stride = K / tickets` for some constant K. Track a `pass` counter; run the process with the smallest pass, then add its stride to its pass. A process with more tickets gets a smaller stride and therefore comes up more often. Lottery is simple and approximate; stride is more even over short intervals but needs per-process progress accounting.

### 5.2 Linux CFS: virtual runtime intuition

The classic Linux **Completely Fair Scheduler (CFS)** aims to divide CPU time fairly among runnable tasks, weighted by their priorities. It tracks **virtual runtime (`vruntime`)**, which advances as a task runs, adjusted for its weight: a lower-weight task’s virtual runtime grows faster for the same real CPU time, while a higher-weight task’s grows more slowly. The scheduler favors the runnable task with the smallest `vruntime`, approximating the task that has received the least weighted service. A red-black tree orders runnable tasks by `vruntime`, supporting efficient selection and updates.

> ⚠️ **Trap:** “Completely fair” describes the scheduler’s fairness goal/model; it does not promise equal CPU time to tasks with different weights or eliminate all latency and implementation trade-offs. Linux scheduling implementation details evolve, so this is the classic CFS mental model.

| Policy | Main question optimized | Core mechanism |
|---|---|---|
| SJF / SRTF | Which job completes sooner on average? | Estimated shortest burst / remaining time |
| RR | How soon can each ready job get a turn? | Fixed quantum, rotate queue |
| Lottery / stride | What share should each job receive? | Tickets and random draw / inverse-ticket stride |
| CFS intuition | Which weighted task has received least service? | Lowest `vruntime` in ordered tree |

---

## 6. Scheduling on multiple CPUs

With multiple cores, the OS must choose both **which process** runs and **where** it runs. Each CPU often has private caches (and translation lookaside buffers). A process that ran recently on CPU 0 may have useful instructions and data already in CPU 0’s cache. Keeping it there can avoid cold-cache reloads. This preference is **cache affinity**. Moving a process is still correct because hardware cache-coherence mechanisms preserve a consistent memory view, but it may run slower while its working data is fetched again.

### 6.1 SQMS: one shared scheduling queue

**Single-Queue Multiprocessor Scheduling (SQMS)** puts runnable work in one global queue that CPUs draw from. It is simple to adapt from a single-CPU scheduler and makes it straightforward to find work, but all CPUs contend on shared queue state, commonly protected by a lock. As core count rises, lock contention can limit scalability. If the next process is simply whichever is next in the global queue, it may bounce among CPUs, harming cache affinity; extra affinity rules can mitigate that but add complexity.

### 6.2 MQMS: one queue per CPU

**Multi-Queue Multiprocessor Scheduling (MQMS)** maintains a separate run queue for each CPU. It reduces contention on one shared queue and naturally keeps a process on the same CPU, preserving cache affinity. But an unlucky assignment can leave one CPU with many jobs while another is idle: **load imbalance**.

**Work stealing** helps: an idle CPU checks another CPU’s queue and takes some runnable work. The system trades a bit of migration and cache disruption for better overall CPU use. Good policies steal only when needed and avoid moving work constantly, balancing affinity against keeping all cores busy.

| Design | Queue organization | Strength | Cost / risk |
|---|---|---|---|
| SQMS | One shared queue | Simple global view; easy to find available work | Lock contention; process migration can hurt cache affinity |
| MQMS | One queue per CPU | Scales queue operations; strong natural affinity | Load imbalance; stealing/migration adds policy complexity |

> ⚠️ **Trap:** Cache affinity is a performance preference, not a correctness requirement. And a queue per CPU does not itself guarantee balanced work: that is why work stealing or another balancing mechanism is needed.

---

## 7. Master algorithm comparison

| Algorithm | Preemptive? | Starvation risk? | Best for | Worst for | Overhead |
|---|---|---|---|---|---|
| FCFS / FIFO | No | Usually low under finite arrivals, but long delays possible | Simple batch queues; arrival-order service | Mixed burst lengths and interactive response (convoy effect) | Low; basic queue operations |
| SJF | No | Yes; long jobs can be perpetually overtaken | Known/estimated bursts, all jobs ready, low average TAT | Unknown bursts, staggered arrivals, fairness/response | Low policy cost; burst prediction is hard |
| SRTF / STCF | Yes | Yes; long remaining jobs can be repeatedly preempted | Minimize average TAT with useful burst estimates | Fairness and predictable response; inaccurate estimates | Timer/preemption/context-switch cost |
| Priority | Either | Yes without aging or other controls | Urgency or service classes | Sustained high-priority arrivals; inversion if locks are involved | Priority bookkeeping; preemption/inheritance may add cost |
| Round Robin | Yes | Low for a finite, functioning queue; new arrivals can still extend waits | Time sharing and first response | Low overhead with tiny `q`; short turnaround when quantum/order is poor | Timer interrupts and context switches; depends on `q` |
| MLQ | Often between queues; within-queue policy varies | Yes under fixed queue priority | Stable, known process classes | Changing behavior and lower-priority progress | Multiple queues and cross-queue policy |
| MLFQ | Yes in the usual design | Reduced via periodic boost; tuning still matters | Mixed, unknown interactive and CPU-heavy jobs | Exact fairness guarantees and poorly tuned workloads | Queue movement, usage accounting, periodic boosts |
| Lottery / stride | Usually quantum-based | Lottery is probabilistic; stride gives systematic shares | Weighted proportional CPU allocation | Exact short-window share with lottery; unknown ticket policy | Ticket/pass accounting and selection |
| CFS (classic model) | Preemptive | Designed for fair service; details depend on weights and runnable set | General-purpose weighted fairness | Optimizing a single metric such as shortest TAT | Tree updates and runtime accounting |
| SQMS / MQMS | Depends on queue policy | Depends on queue policy and balancing | Multi-core execution (with different trade-offs) | SQMS: scale/affinity; MQMS: imbalance without stealing | SQMS lock contention; MQMS balancing/migration |

No algorithm wins every column. Pick the policy by stating the objective, workload assumptions, and acceptable overhead before calling one scheduler “best.”

---

## 8. A reliable way to solve scheduling questions

1. Write each process’s arrival time and CPU burst (and priority or quantum where relevant).
2. State policy details: preemption rule, tie-breaking rule, priority-number direction, and whether switch cost is ignored.
3. Draw the timeline. At every arrival, completion, I/O yield, or quantum boundary, rebuild the ready set and choose according to policy.
4. Record each process’s first-run time and completion time.
5. Calculate `RT = first run − AT`, `TAT = CT − AT`, then `WT = TAT − BT` when the one-burst assumption applies.
6. Average only after checking every row. Verify `TAT = WT + BT` per process.

> ⚠️ **Trap:** A Gantt chart can be visually plausible and still be wrong if an arrival at an exact quantum boundary is enqueued in the wrong order. State a tie-breaking convention and apply it consistently.

---

## Interview Q&A

**Q1. What does a CPU scheduler do?**  
It selects a runnable process from the ready queue for a CPU. The dispatcher performs the actual state save/restore and handoff.

**Q2. Preemptive vs non-preemptive?**  
A preemptive scheduler may take the CPU from a running process, often on a timer interrupt or a higher-priority arrival. A non-preemptive one waits for the process to block or finish.

**Q3. Define turnaround, waiting and response time.**  
`TAT=CT−AT`; for one CPU burst, `WT=TAT−BT`; `RT=First Run−AT`. TAT spans arrival to finish, WT counts ready-queue delay, and RT ends at the first CPU turn.

**Q4. Why can better turnaround hurt response time?**  
A shortest-job policy may finish small jobs quickly but make later or long jobs wait before their first run. RR gives earlier turns, though it can increase completion delay and switching overhead.

**Q5. What is the convoy effect?**  
In FCFS, a long CPU burst at the queue head makes many short jobs wait behind it, like several quick errands stuck behind one large checkout.

**Q6. Under what assumptions is SJF optimal for average waiting time?**  
All jobs are ready together, burst lengths are known, there is one CPU, and average waiting/turnaround is the objective. Those assumptions rarely hold perfectly in a live system.

**Q7. How does SRTF differ from SJF?**  
SRTF preempts when a process with a shorter remaining CPU time becomes ready. SJF is non-preemptive once a job starts its burst.

**Q8. How can a scheduler estimate CPU bursts?**  
It can use exponential averaging: `τ(n+1)=αt(n)+(1−α)τ(n)`, combining the latest burst with the previous estimate. It is only a prediction.

**Q9. What is starvation, and how does aging help?**  
Starvation is indefinite delay while other work keeps being selected. Aging gradually raises a waiting process’s priority so it can eventually compete.

**Q10. Explain priority inversion and inheritance.**  
A high-priority process waits for a lock held by a low-priority one, while medium-priority work prevents the lock holder from running. Temporarily inheriting the blocked high priority lets the lock holder release the resource sooner.

**Q11. What does Round Robin’s quantum control?**  
A small quantum improves first response but increases timer and context-switch overhead. A very large quantum makes RR approach FCFS and delays later jobs’ first turns.

**Q12. How do MLQ and MLFQ differ?**  
MLQ fixes a process in a category queue; MLFQ moves processes based on observed CPU use and I/O behavior, then periodically boosts them to limit starvation.

**Q13. How does MLFQ prevent a process from gaming I/O yields?**  
It tracks cumulative CPU time used at a priority level. Several short runs separated by I/O still consume the same allotment and eventually trigger demotion.

**Q14. Lottery vs stride scheduling?**  
Lottery randomly selects among tickets, yielding the desired share over time probabilistically. Stride deterministically runs the process with the smallest pass value, using inverse ticket count as stride.

**Q15. What is the classic CFS mental model?**  
Track weighted virtual runtime and select the runnable task with the least `vruntime`, traditionally using a red-black tree to order candidates.

**Q16. Why does cache affinity matter on multiple CPUs?**  
A process may reuse cache and TLB state on the CPU where it ran before. Keeping it there can improve speed, though migrating it remains correct.

**Q17. Compare SQMS and MQMS.**  
SQMS shares one queue, which can create lock contention and migration. MQMS gives each CPU a queue, improving affinity and scalability, but needs work stealing or another way to address imbalance.

**Q18. What should you do first when given a scheduling problem?**  
State the preemption, tie-breaking and priority conventions; draw the timeline from arrivals and policy events; then compute first run, completion, RT, TAT and WT row by row.

---

## Self-check (cover and recall)

- [ ] I can explain the CPU/I/O burst cycle with an everyday analogy and say why a ready queue exists.
- [ ] I can distinguish preemptive from non-preemptive scheduling and name all four decision-point transitions.
- [ ] I can explain what scheduler and dispatcher each do, and why context switches have a cost.
- [ ] I can define AT, BT, CT, TAT, WT, RT, throughput and CPU utilization precisely.
- [ ] I can explain why optimizing turnaround and response can pull a policy in different directions.
- [ ] I can reproduce the FCFS convoy example and verify every metric from its Gantt chart.
- [ ] I can show why SJF minimizes average waiting when all bursts are known and arrive together, then explain burst prediction and starvation.
- [ ] I can redo the staggered SRTF example and compare remaining—not original—burst lengths at each arrival.
- [ ] I can distinguish preemptive and non-preemptive priority scheduling, explain starvation and aging, and walk through priority inversion and inheritance.
- [ ] I can calculate the `q=2` RR example and describe the small-quantum and large-quantum limits.
- [ ] I can state the difference between fixed MLQ membership and adaptive MLFQ movement.
- [ ] I can recite the five MLFQ rules, explain periodic boosts, and show why cumulative allotment accounting prevents I/O gaming.
- [ ] I can explain ticket shares, lottery’s probabilistic nature, stride’s pass value, and the classic CFS `vruntime` model.
- [ ] I can define cache affinity and compare SQMS lock contention with MQMS load imbalance and work stealing.
- [ ] I can use the master table to identify each policy’s objective, risk and overhead without claiming one algorithm is universally best.
