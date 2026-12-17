# 05. Deadlocks: Conditions, Handling & Banker's Algorithm

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and [OSTEP Chapter 32: Threads Bugs](./Resources/ostep/threads-bugs.pdf).

> **Interview TL;DR:** A deadlock is a permanent wait in which every participant holds something another needs. Four conditions must coexist: mutual exclusion, hold-and-wait, no preemption and circular wait. Prevention breaks one condition; avoidance grants requests only when the resulting state is safe (Banker's Algorithm); detection finds existing cycles and recovery breaks them; many general-purpose OSes simply ignore rare application deadlocks. A one-instance resource graph cycle proves deadlock; with multiple instances it only signals possibility.

## 1. Deadlock from first principles

A process or thread commonly follows **request → use → release** for a resource: it asks for a lock, uses the protected data, then unlocks it. Resources include mutexes, files, memory frames, devices and CPU time. A resource type can have one or several identical instances.

Imagine two people in a narrow hallway, each holding one key and waiting for the other key. Neither can proceed until the other lets go. In software, the “keys” are locks and the waiting can last forever.

```text
T1: lock(A) → lock(B) → ... → unlock(B) → unlock(A)
T2: lock(B) → lock(A) → ... → unlock(A) → unlock(B)
```

If T1 acquires A and T2 acquires B, T1 waits for B while T2 waits for A. Each holds a lock and neither reaches its unlock: deadlock. The bug may disappear in testing because timing determines which thread gets each lock first.

### Deadlock, starvation and livelock

| Problem | What happens | Example |
|---|---|---|
| **Deadlock** | A group waits forever on one another; no member can make progress | T1 holds A and waits for B; T2 holds B and waits for A |
| **Starvation** | One participant waits indefinitely while others keep making progress | A low-priority process repeatedly loses a resource to higher-priority processes |
| **Livelock** | Participants keep running and reacting, but their actions make no useful progress | Two threads detect a collision, release locks, retry together, and collide again forever |

> ⚠️ **Trap:** “The program is stuck” does not by itself mean deadlock. Check whether all relevant participants are blocked in a cycle, whether one is merely being perpetually bypassed (starvation), or whether they are active but futilely retrying (livelock).

## 2. The four Coffman conditions

A deadlock is possible only when **all four** conditions hold at the same time. Each describes a different part of the stalemate; breaking any one prevents a deadlock (though it may introduce other costs).

1. **Mutual exclusion:** At least one resource is non-shareable: only one process can use that instance at a time. A mutex is deliberately exclusive; two writers cannot safely modify the same unprotected state simultaneously.
2. **Hold and wait:** A process holds one or more resources while requesting additional resources held by others. T1 holding A while asking for B is the classic example.
3. **No preemption:** A resource cannot be forcibly taken away; its holder releases it voluntarily. A mutex owner normally must unlock it.
4. **Circular wait:** There is a closed chain of processes, each waiting for a resource held by the next: P0 waits for P1, P1 waits for P2, …, Pn waits for P0.

Mutual exclusion alone is not enough: a process can use an exclusive lock and release it without waiting. Hold-and-wait alone is not enough if resources can be safely taken back. The circular chain closes the dependency loop. Deadlock needs the whole combination.

## 3. Resource Allocation Graphs (RAG)

A RAG draws processes as circles and resource types as squares. A **request edge** `P → R` means process P is waiting for an instance of R. An **assignment edge** `R → P` means an instance of R is allocated to P. For multiple instances, mark the number of dots inside the resource square.

### One instance per resource type

```text
      request             assignment
 (P1) ───────→ [A] ─────────────→ (P2)
  ↑                                  │
  │                                  │ request B
  └──────── [B] ←────────────────────┘
             assignment to P1
```

Here P1 holds B and requests A, while P2 holds A and requests B. The cycle is a deadlock. With **one instance of every resource type**, a cycle is both **necessary and sufficient** for deadlock.

### Multiple instances: cycle is not proof

```text
       A (2 instances)                 B (1 instance)
       •       •                       •
      [ A ] ─────→ (P1) ──request──→ [ B ] ─────→ (P2)
       ↑                                             │
       └────────────────────request A───────────────┘
```

Suppose P1 holds one A and waits for B; P2 holds B and requests A. The graph has a cycle, but if the second A instance is free or can become free, P2 may finish and release B. Thus with **multiple instances**, a cycle is necessary for deadlock but is **not sufficient**. Inspect available instances and requests before concluding.

> ⚠️ **Trap:** “Cycle means deadlock” is only an exact rule in the single-instance case. For multiple instances, cycle means investigate.

## 4. Four ways an OS can handle deadlocks

| Strategy | Core question | Typical trade-off |
|---|---|---|
| Prevention | Can we make one Coffman condition impossible? | Simple guarantee, often restricts resource use or concurrency |
| Avoidance | Is this particular allocation still safe? | Flexible, requires advance maximum-demand information and checking overhead |
| Detection and recovery | Has a deadlock happened, and how do we break it? | Permits concurrency; recovery can lose work |
| Ignorance | Is handling rarer than the cost of handling every request? | Practical for ordinary application locks; deadlocks remain possible |

### 4.1 Prevention: break a condition by construction

**Break mutual exclusion.** Make a resource shareable when correctness allows it: read-only files can be read concurrently; spooling queues device work so processes write to a shared queue rather than exclusively holding a printer. Lock-free data structures can remove a mutex bottleneck, but require careful algorithms and do not make every resource shareable. Some resources (a mutex-protected update, a physical device operation) inherently require exclusive access, so this condition is not always removable.

**Break hold-and-wait.** Require a process to request all needed resources atomically before it starts, or require it to release everything before requesting more. This prevents “hold A while waiting for B.” It can waste resources when a process reserves resources early, and processes may not know their full needs. Releasing and reacquiring can also be awkward when state must remain protected.

**Break no-preemption.** If a request cannot be granted immediately, make the process release its held resources and retry later. In code, `pthread_mutex_trylock` can fail immediately instead of blocking; release the first lock, back off (often with randomized delay), then retry. This is an application-level protocol, not a license to forcibly unlock another thread’s mutex. It can cause livelock, repeated work and starvation without backoff/fairness.

**Break circular wait.** Impose one total order on lock acquisition. Give each lock a stable rank and acquire only in increasing rank order; e.g. `address(L1) < address(L2)`. Every thread must follow the same rule, including helper functions. A cycle would require ranks to increase all the way around and return to the starting rank, which is impossible. The cost is that code must know and obey the ordering; dynamic lock sets need sorting first.

> ⚠️ **Trap:** A lock-order rule only works if every path obeys it. One helper that acquires a lower-ranked lock while holding a higher-ranked one reintroduces the cycle.

Encapsulation is another practical defense from OSTEP: hide locks inside the object that owns the protected state, expose operations rather than lock handles, and avoid callers acquiring internal locks in arbitrary order. This reduces the number of lock-order relationships programmers must reason about.

### 4.2 Avoidance and Banker's Algorithm

Avoidance asks before granting a request: **if I grant this now, is there still some order in which every process can finish?** Each process must declare its maximum demand in advance. Like a banker deciding whether a loan leaves enough cash to satisfy all customers eventually, the OS provisionally grants a request only if the resulting state remains safe.

#### Safe, unsafe and deadlocked states

A state is **safe** if there is a safe sequence: an ordering in which each process’s remaining need can be met from currently available resources plus resources released by earlier completed processes. An **unsafe** state has no such guaranteed sequence. It is not necessarily already deadlocked: future requests may happen to be modest, but the OS can no longer guarantee completion for every permitted request pattern. A **deadlocked** state has a set of processes that are actually blocked in a cycle.

```text
All resource states
┌──────────────────────────────────────────┐
│ Safe states                              │
│                                          │
│       Unsafe states                      │
│       ┌──────────────────────┐           │
│       │ Deadlocked states    │           │
│       │ (subset of unsafe)   │           │
│       └──────────────────────┘           │
└──────────────────────────────────────────┘
```

The nesting emphasizes **deadlocked ⇒ unsafe**, but **unsafe ⇏ deadlocked**.

#### Worked Safety Algorithm example

Five processes share three resource types A, B and C. Values are instance counts.

```text
Total resources: A=10, B=5, C=7
Available:       A=3,  B=3, C=2

             Allocation       Max              Need = Max − Allocation
             A  B  C           A  B  C          A  B  C
P0           0  1  0           7  5  3          7  4  3
P1           2  0  0           3  2  2          1  2  2
P2           3  0  2           9  0  2          6  0  0
P3           2  1  1           2  2  2          0  1  1
P4           0  0  2           4  3  3          4  3  1
```

`Need` is the maximum additional amount the process may still request. The safety test initializes `Work = Available = (3,3,2)` and marks every process unfinished. Find an unfinished process with `Need ≤ Work`; pretend it finishes, then add its allocation back to Work.

| Step | Process that fits | Why it fits | Work after it finishes |
|---|---|---|---|
| Start | — | Work = (3,3,2) | (3,3,2) |
| 1 | P1 | Need (1,2,2) ≤ Work | (5,3,2) |
| 2 | P3 | Need (0,1,1) ≤ Work | (7,4,3) |
| 3 | P4 | Need (4,3,1) ≤ Work | (7,4,5) |
| 4 | P0 | Need (7,4,3) ≤ Work | (7,5,5) |
| 5 | P2 | Need (6,0,0) ≤ Work | (10,5,7) |

All processes can finish, so this state is safe. One safe sequence is **⟨P1, P3, P4, P0, P2⟩**. There may be other safe sequences; the algorithm needs to find one, not a unique one.

#### Resource-Request Algorithm: accept and deny examples

For a request by Pi, check in order: (1) `Requesti ≤ Needi`; otherwise it exceeds the declared maximum. (2) `Requesti ≤ Available`; otherwise Pi must wait. (3) Tentatively subtract the request from Available, add it to Allocationi, subtract it from Needi, and run the safety test. Keep the allocation only if the resulting state is safe.

**Accepted request:** P1 asks for `(1,0,2)`. It is within its Need `(1,2,2)` and Available `(3,3,2)`. Tentatively, Available becomes `(2,3,0)`, P1 Allocation `(3,0,2)`, Need `(0,2,0)`. Safety check: P1 can finish, producing Work `(5,3,2)`; then P3 → `(7,4,3)`, P4 → `(7,4,5)`, P0 → `(7,5,5)`, P2 → `(10,5,7)`. Safe, so grant it.

**Denied as unsafe:** From the original state, P4 asks for `(3,3,0)`. It is within Need `(4,3,1)` and Available `(3,3,2)`, but after tentative grant Available is `(0,0,2)` and P4 Need is `(1,0,1)`. No process fits: P0 needs `(7,4,3)`, P1 `(1,2,2)`, P2 `(6,0,0)`, P3 `(0,1,1)`, P4 `(1,0,1)`. The tentative state is unsafe, so deny/defer the request and leave the original state unchanged. “Denied” here means unsafe under the declared maximums, not that deadlock has already occurred.

Banker’s Algorithm is rarely used as a universal general-purpose OS policy because it needs each process’s maximum demands in advance, while real processes and resource needs are dynamic; resources may be added or removed; and repeatedly checking safety costs roughly `O(m × n²)` for `n` processes and `m` resource types. It fits better where demands are bounded and known.

### 4.3 Detection and recovery

A system that neither prevents nor avoids deadlock can let it happen, detect it, then recover. Detection can be periodic or triggered by symptoms; waiting too long risks more blocked work, while checking constantly costs CPU time.

**Single instance of each resource type: Wait-For Graph.** Remove resource nodes from the RAG and draw `Pi → Pj` when Pi waits for a resource held by Pj.

```text
(P1) ──waits for──→ (P2) ──waits for──→ (P3)
  ↑                                          │
  └──────────────── waits for ───────────────┘
```

A cycle exists exactly when there is deadlock in the single-instance case. A standard graph traversal / DFS detects a cycle in `O(V + E)` time, where V is processes and E is wait edges.

**Multiple instances: detection algorithm.** Use `Available`, each process’s current `Allocation`, and current outstanding `Request` (not maximum `Need`). Initialize `Work = Available`; mark a process finishable if it has no allocation or `Requesti ≤ Work`. Pretend it finishes, add `Allocationi` to Work, and repeat. Any allocated process that cannot be marked finishable is part of the detected deadlocked set (or blocked behind it, depending on the graph). This resembles the safety test but uses actual outstanding requests rather than `Need = Max − Allocation`.

**Recovery option 1 — terminate processes.** Abort all deadlocked processes for a fast reset, but lose all their work. Or abort one at a time, rerunning detection until the cycle disappears. Victim choice can consider priority, work already completed, resources held and still needed, restart cost, and user impact. Repeatedly choosing the same low-priority process can starve it.

**Recovery option 2 — preempt resources.** Take a resource from a victim and give it to another process to break the cycle. This only works for resources whose state can be safely saved and restored. The victim may need rollback to a checkpoint before the resource was used; without a checkpoint, the result may be corrupted. Track rollback/victim counts or increase a victim’s protection after repeated rollbacks to avoid starving the same process.

> ⚠️ **Trap:** “Preemption” is not universally safe. You cannot casually steal a mutex from a thread halfway through a data structure update; recovery must preserve a valid state.

### 4.4 Deadlock ignorance: the Ostrich Algorithm

The Ostrich Algorithm means choosing to ignore deadlocks because prevention, avoidance and detection impose costs on every operation while many application deadlocks are rare and local. General-purpose operating systems such as Linux, Windows and macOS mostly do not run a global Banker-style analysis over arbitrary user-process locks. They provide primitives and debugging/diagnostic tools; application code is expected to use locks correctly. The OS still handles its own kernel resources and can recover from some system-level failures, but it generally cannot infer a safe victim for every user-level mutex cycle.

This is a performance-versus-rarity trade-off: broad runtime tracking would add complexity and overhead to common operations to prevent an uncommon bug. A deadlocked app may need to be restarted or terminated by the user or supervisor.

## Interview Q&A

**Q1. Define deadlock.** A set of processes is deadlocked when each waits for an event/resource that only another member of the set can provide, so none can progress.

**Q2. What are the four Coffman conditions?** Mutual exclusion, hold-and-wait, no preemption and circular wait; all must coexist for deadlock.

**Q3. Deadlock versus starvation?** Deadlock blocks a cycle with no member progressing; starvation lets others progress while one participant is indefinitely bypassed.

**Q4. Deadlock versus livelock?** Deadlocked participants are blocked; livelocked participants run and react but make no useful progress.

**Q5. What do RAG edge directions mean?** `P → R` is a request; `R → P` is an assignment.

**Q6. Does a RAG cycle prove deadlock?** Yes, if every resource type has one instance. With multiple instances, a cycle is necessary but not sufficient.

**Q7. How does total lock ordering prevent circular wait?** Every lock acquisition moves upward in one strict total order, so a dependency cycle would require an impossible strict increase back to its start.

**Q8. Safe versus unsafe state?** Safe means some completion order exists for every process’s declared maximum demand. Unsafe means no guaranteed sequence; it may or may not already be deadlocked.

**Q9. What is a safe sequence?** An ordering where each process’s remaining Need can be met by current Work plus resources released by earlier completed processes.

**Q10. What does the Banker’s Resource-Request Algorithm check?** Request within Need, request within Available, then whether tentative allocation leaves the state safe.

**Q11. Why is Banker rarely used in general-purpose OSes?** Maximum demands are hard to know, workloads/resources change dynamically, and repeated safety checks add overhead.

**Q12. How do you detect single-instance deadlock?** Build a Wait-For Graph and check for a cycle, commonly with DFS in `O(V+E)`.

**Q13. How does multi-instance detection differ from safety checking?** It uses actual outstanding `Request` rather than maximum remaining `Need` and identifies processes unable to finish from current resources.

**Q14. Name two recovery approaches.** Terminate one or more processes, or preempt resources with victim selection and rollback/checkpointing where safe.

**Q15. Why ignore deadlocks?** Global prevention/detection costs can outweigh the frequency and impact of rare application-level lock bugs.

## Self-check (cover and recall)

- [ ] I can define deadlock and explain the two-thread A/B lock-order bug.
- [ ] I can distinguish deadlock, starvation and livelock with examples.
- [ ] I can explain why all four Coffman conditions must hold and name a way to break each.
- [ ] I can draw a RAG and label request versus assignment edges.
- [ ] I can state and illustrate the one-instance and multiple-instance cycle rules.
- [ ] I can compare prevention, avoidance, detection/recovery and ignorance.
- [ ] I can distinguish safe, unsafe and deadlocked states and explain `Unsafe ≠ Deadlocked`.
- [ ] I can calculate Need and reproduce the full five-process safety sequence.
- [ ] I can test an accepted request and an unsafe denied request with Banker’s algorithm.
- [ ] I can explain why general-purpose OSes rarely use Banker’s algorithm.
- [ ] I can describe Wait-For Graph detection and its `O(V + E)` cost.
- [ ] I can explain multi-instance detection, termination, preemption, rollback and starvation protection.
- [ ] I can explain why ordinary OSes often ignore user-process deadlocks.
