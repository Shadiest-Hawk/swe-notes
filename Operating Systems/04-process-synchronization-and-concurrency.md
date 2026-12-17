# 04. Process Synchronization & Concurrency Primitives

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP chapters [threads-locks.pdf](./Resources/ostep/threads-locks.pdf), [threads-cv.pdf](./Resources/ostep/threads-cv.pdf), [threads-sema.pdf](./Resources/ostep/threads-sema.pdf), [threads-bugs.pdf](./Resources/ostep/threads-bugs.pdf), and [threads-monitors.pdf](./Resources/ostep/threads-monitors.pdf).

> **Interview TL;DR:** Concurrency lets multiple threads make progress during overlapping time; synchronization makes their shared-data interactions correct. A race occurs when the result depends on an uncontrolled interleaving. Protect invariants with atomic operations and locks, wait for state changes with condition variables, and count resource permits with semaphores. Correct critical-section solutions require mutual exclusion, progress, and bounded waiting. Know the trade-offs: spin versus block, mutex ownership versus semaphore signaling, Mesa condition-variable loops, and deadlock/starvation in classic problems. Also recognize non-deadlock bugs: atomicity violations and order violations.

---

## 1. Threads, interleavings, and the race condition

A thread is an independently scheduled path of execution inside a process. Threads in a process share its address space, so a variable such as `balance` can be accessed by several threads. The scheduler may pause one thread between any two machine instructions and run another. The resulting instruction ordering is an **interleaving**.

Suppose `counter` starts at 10 and two threads each execute `counter++`. At source level this looks like one operation; at machine level it is commonly a load, add, and store.

```text
Thread A                 Thread B                 counter
load counter → 10                                  10
                          load counter → 10        10
add 1 → 11                                         10
                          add 1 → 11               10
store 11                                          11
                          store 11                 11
```

The expected result is 12, but the actual result is 11: one update was lost. This is a **race condition**: correctness depends on which thread happens to run first. The vulnerable region that reads or changes shared state is the **critical section**.

> ⚠️ **Trap:** A race is not simply “two threads run at once.” Concurrent reads of immutable data are usually fine. A race matters when unsynchronized accesses can conflict and change the result or violate an invariant.

### 1.1 The critical-section problem: three requirements

A solution is judged by three properties, not merely by whether it seems to work in one trace.

| Requirement | Meaning | What failure looks like |
|---|---|---|
| **Mutual exclusion** | At most one participant is in the critical section at a time. | Two cashiers both read inventory as 1 and sell the last item, leaving inventory inconsistent. |
| **Progress** | If nobody is inside and some participants want to enter, choosing the next one cannot be postponed forever by threads that are not trying to enter. | A protocol waits for a thread that is idle and has no intention to enter; the interested thread is stuck despite an empty critical section. |
| **Bounded waiting** | After a thread requests entry, there is a finite bound on how many times others may enter before it gets its turn. | A fast/high-priority thread repeatedly wins and a waiting thread starves forever. |

Mutual exclusion is **safety** (“nothing bad happens”); progress and bounded waiting are **liveness** (“something good eventually happens”). These are distinct: a lock can prevent simultaneous entry yet still starve a contender.

## 2. Software protocols and hardware support

### 2.1 Why one flag or one turn is not enough

A shared `busy` flag seems tempting:

```c
if (!busy) {
    busy = true;
    critical_section();
    busy = false;
}
```

The check and assignment are separate. A and B can both read `false` before either stores `true`; both enter. The flag itself is shared data and needs atomic protection.

A strict `turn` protocol grants access only to a designated thread. It prevents simultaneous entry, but if it is A's turn while A does not want to enter, B waits pointlessly. That violates progress. A protocol based only on “whose turn?” can therefore be safe but not live.

### 2.2 Peterson’s solution (two threads)

Peterson combines intent flags with a tie-breaker. `flag[i]` means thread `i` wants the critical section; `turn` gives the other thread priority when both want in.

```c
// Shared, initially false; turn may start as either 0 or 1.
bool flag[2] = { false, false };
int turn;

void lock(int i) {
    int j = 1 - i;
    flag[i] = true;       // announce intent
    turn = j;             // let the other thread go first if it also wants in
    while (flag[j] && turn == j) {
        ;                 // wait
    }
}

void unlock(int i) {
    flag[i] = false;
}
```

If only A wants to enter, `flag[B]` is false, so A does not wait. If both want to enter, both flags are true, but `turn` can hold only one value. The thread that yielded priority waits; the other proceeds. On exit, it clears its flag, allowing the waiter through. Under the classic sequentially consistent memory model, the protocol provides mutual exclusion, progress, and bounded waiting for two threads.

> ⚠️ **Trap:** This is a proof about an abstract memory model, not a drop-in modern production lock. CPUs and compilers may reorder or buffer loads and stores; one core may not observe writes in the assumed order. Real implementations need atomic operations and the appropriate memory-order guarantees/fences. `volatile` alone does not make a protocol atomic or establish cross-thread ordering.

### 2.3 Disabling interrupts

On a single processor, kernel code can temporarily disable interrupts while manipulating a tiny critical section. The timer interrupt cannot preempt the current code, so another thread will not be scheduled on that CPU during the interval.

It is not a general user-space lock: a user program must not be allowed to suppress system scheduling or device handling. It also fails on a multiprocessor: disabling interrupts on CPU 0 does not stop CPU 1 from accessing the same memory. Kernel use is narrowly controlled because long interrupt-disabled regions harm responsiveness.

### 2.4 Atomic hardware primitives

Hardware supplies read-modify-write operations that appear indivisible with respect to other cores. They are building blocks for locks and lock-free algorithms.

**Test-and-Set (TAS)** atomically returns the old value and sets a memory word to true:

```c
bool test_and_set(atomic_bool *p); // atomic: old = *p; *p = true; return old

while (test_and_set(&locked)) { /* spin */ }
// critical section
atomic_store(&locked, false);
```

Only one contender sees the old value `false`; the rest spin. TAS gives exclusion, but a plain TAS lock has no fairness guarantee.

**Compare-and-Swap (CAS)** changes a location only if it still equals an expected value:

```c
bool cas(int *p, int expected, int desired); // atomic
while (!cas(&locked, 0, 1)) { /* retry */ }
// critical section
atomic_store(&locked, 0);
```

CAS is useful beyond locks (for example, updating a pointer only if nobody changed it). Algorithms must also consider the **ABA problem**: a location can change A→B→A, making a CAS comparison see A and miss the intermediate change.

**Load-Linked / Store-Conditional (LL/SC)**: LL reads a location and marks it; SC stores only if no conflicting write occurred since that LL. If SC fails, retry. This can avoid some ABA issues because success depends on intervening writes, though details vary by architecture.

**Fetch-and-Add** atomically adds a value and returns the old value. It enables a **ticket lock**:

```c
atomic_int next = 0, serving = 0;
void lock(void) {
    int mine = fetch_add(&next, 1);
    while (atomic_load(&serving) != mine) { /* spin */ }
}
void unlock(void) {
    fetch_add(&serving, 1);
}
```

Tickets are served in arrival order. A caller has only finitely many earlier tickets ahead of it, so this supplies bounded waiting (assuming holders eventually release). It may create a “thundering herd” of cache traffic as all waiters watch `serving`.

> ⚠️ **Trap:** Atomicity and memory ordering are related but different. An atomic operation prevents a torn/interleaved update; acquire/release ordering ensures critical-section writes become visible to the next lock holder.

### 2.5 Spinlocks, blocking mutexes, and futexes

A **spinlock** repeatedly checks until a lock becomes free. It avoids sleeping/waking overhead and can be a good fit when a critical section is extremely short and another core can release the lock soon. On a single core, a spinning thread may consume the CPU that the lock holder needs to run, making progress worse. Long waits waste CPU on any system.

A **blocking mutex** parks a contending thread so the scheduler can run something else, then wakes it when the lock becomes available. Parking costs time (kernel/scheduler transitions), so blocking is poor for a lock expected to be held only a few instructions.

A **futex** (fast user-space mutex mechanism on Linux) keeps the uncontended lock path in user space using atomics. The kernel is involved when a thread must sleep or wake. This supports a **two-phase** strategy: spin briefly, then block if contention persists. It combines quick uncontended acquisition with efficient long waits.

| Situation | Usually preferable | Reason |
|---|---|---|
| Tiny critical section; other core likely running holder | Spin briefly | Avoid park/wake cost |
| Long or unpredictable wait | Blocking mutex | Do useful work instead of burning CPU |
| Single core, holder may be preempted | Blocking | Spinner can prevent holder from running |
| General-purpose runtime | Adaptive/hybrid | Short spin, then sleep |

## 3. Mutexes and semaphores

A **mutex** is an ownership lock: a thread acquires it, enters the protected region, then the owning thread releases it. Ownership helps detect misuse and supports **priority inheritance** in some mutex implementations: if a low-priority owner blocks a high-priority thread, temporarily boost the owner's priority so it can finish and release the mutex.

A **semaphore** is a counter manipulated through atomic operations commonly named `wait`/`P` and `signal`/`V`. `wait` consumes a permit if one exists, otherwise blocks; `signal` adds a permit and may wake a waiter. A semaphore is a signaling/resource-counting primitive, not inherently owned by the thread that waited. One thread can signal an event for another.

| Property | Mutex | Binary semaphore | Counting semaphore |
|---|---|---|---|
| State | Locked/unlocked | 0/1 permit | Nonnegative permit count (conceptually) |
| Main purpose | Exclusive ownership of a critical section | One permit or event-like signal | Limit access to N resource instances |
| Ownership | Owner should unlock | No owner required by the primitive | No owner required by the primitive |
| Example | Protect a linked list | Signal “initialization complete” | Five database connections |
| Priority inheritance | Often supported by mutex APIs | Generally not intrinsic | Generally not intrinsic |

> ⚠️ **Trap:** A binary semaphore can imitate mutual exclusion, but it is not automatically a mutex. In particular, semaphore signaling may be performed by a different thread; mutex unlock generally requires the owner. Also, the claim “semaphore value equals available resources” is useful for counting semaphores, not every binary/event use.

A correct semaphore implementation blocks rather than loops when no permit is available: enqueue the caller, mark it blocked, and let the scheduler run another thread. `signal` wakes a waiter or records a permit. This is why semaphores can avoid busy waiting.

## 4. Condition variables and monitors

### 4.1 Waiting for a condition without spinning

A lock protects data, but sometimes a thread needs a **state change** before it can proceed: a consumer waits for a buffer item; a producer waits for free space. Repeatedly checking the state wastes CPU. A condition variable lets a thread sleep until another thread signals that the state may have changed.

A condition variable is always paired with a mutex protecting the predicate. Conceptually, `wait(cv, mutex)` atomically releases the mutex and goes to sleep; when awakened, it reacquires the mutex before returning. Atomic release-and-sleep closes the lost-wakeup gap: otherwise a signal could happen after the waiter checks the condition but before it actually sleeps.

```c
lock(mutex);
while (!condition_is_true(shared_state)) {
    wait(cv, mutex);  // unlock + sleep atomically; reacquire before return
}
use(shared_state);
unlock(mutex);
```

### 4.2 Mesa semantics: always use `while`

Most common condition variables use **Mesa semantics**: `signal` makes a waiter runnable, but the signaling thread keeps running and still holds the mutex until it unlocks. The awakened thread competes to reacquire the mutex; it is not handed the lock immediately. Another thread may consume or alter the condition first. Implementations may also have spurious wakeups.

```text
Consumer A: sees buffer empty; wait (releases mutex)
Producer:   inserts one item; signal(not_empty); keeps mutex
Consumer B: acquires mutex first; removes the item; unlocks
Consumer A: wakes, reacquires mutex; buffer is empty again
```

With `if (empty) wait(...)`, A would proceed incorrectly. With `while (empty) wait(...)`, it checks again and sleeps if needed.

> ⚠️ **Trap:** A condition-variable signal is not a stored event or a resource permit. If nobody is waiting, the signal may have no lasting effect. The **predicate** is the durable state; always check it under the mutex in a loop.

### 4.3 Monitors

A **monitor** packages shared state, the lock that protects it, and condition variables with operations that access that state. It makes the synchronization boundary explicit: callers invoke monitor methods rather than freely manipulating its internals. Java’s `synchronized` methods/blocks provide monitor locking; `wait()` releases that monitor’s lock while waiting, and `notify()`/`notifyAll()` wake waiters (which must reacquire the lock). Correct Java code still checks predicates in `while` loops.

## 5. Classic synchronization problems

### 5.1 Producer-consumer: bounded buffer

A bounded buffer has capacity `N`. Producers must wait when full; consumers must wait when empty. The invariant is `0 ≤ count ≤ N`. A mutex protects the buffer and `count`; two condition variables represent the predicates.

```c
put(item x) {
    lock(m);
    while (count == N) wait(not_full, m);
    buffer[in] = x; in = (in + 1) % N; count++;
    signal(not_empty);
    unlock(m);
}

item get() {
    lock(m);
    while (count == 0) wait(not_empty, m);
    item x = buffer[out]; out = (out + 1) % N; count--;
    signal(not_full);
    unlock(m);
    return x;
}
```

The signal occurs after changing the predicate while still holding the mutex. Multiple producers/consumers remain correct because each awakened thread rechecks its predicate.

A semaphore solution tracks available slots (`empty` starts at N), available items (`full` starts at 0), and mutual exclusion (`mutex` starts at 1):

```c
// producer
wait(empty);       // reserve a slot before entering the buffer critical section
wait(mutex);
insert(x);
signal(mutex);
signal(full);      // publish an item

// consumer
wait(full);        // reserve an item
wait(mutex);
x = remove();
signal(mutex);
signal(empty);     // publish a free slot
```

Ordering matters. Do not acquire `mutex` and then block on `empty` or `full`: a producer could hold the mutex while waiting for space, preventing a consumer from acquiring it to remove an item and create space. Reserve the counting permit first, then take the short buffer lock. Release the mutex before publishing the opposite permit.

> ⚠️ **Trap:** `empty + full == N` is a useful invariant when permits are accounted for, but an in-flight producer/consumer may temporarily hold a permit outside the buffer. Reason about reserved permits as well as stored items.

### 5.2 Readers-writers

The shared object can be read by many readers simultaneously, but a writer needs exclusive access. A reader-preference design lets readers enter whenever no writer currently holds the resource; the first reader locks out writers and the last reader releases that exclusion. If readers keep arriving, a writer can starve.

A writer-preference or fair design prevents new readers from continually cutting ahead once a writer is queued. Fair queues or turnstiles can provide bounded waiting, at the cost of sometimes making readers wait even while a reader is active. The policy choice is a trade-off among throughput, reader latency, writer latency, and starvation freedom.

> ⚠️ **Trap:** “Readers-writers lock” does not imply a fairness policy. State explicitly whether readers, writers, or arrival order receive preference.

### 5.3 Dining philosophers

Five philosophers sit around a table with one fork between each pair. Each alternates thinking and eating; eating requires both adjacent forks. Treat each fork as a binary semaphore, initially available.

The deadlock trace is exact and simple:

```text
P0 takes left fork 0     P1 takes left fork 1     ... P4 takes left fork 4
P0 waits for fork 1      P1 waits for fork 2      ... P4 waits for fork 0
```

Every fork is held, each philosopher waits for the next, and the circular wait has no release. No one can eat and put down a fork.

Three standard deadlock-free fixes:

1. **Asymmetric order:** odd philosophers pick left then right; even philosophers pick right then left. This breaks the uniform circular chain of resource acquisition.
2. **Allow at most N−1 philosophers to try at once:** a semaphore initialized to 4 for five philosophers guarantees at least one philosopher can obtain both forks, assuming the permit and fork protocol is used correctly.
3. **Acquire both forks atomically:** a monitor protects fork state and grants a philosopher both forks only when both are free; otherwise the philosopher sleeps. No philosopher holds one fork while waiting for the other.

These fixes address deadlock; a complete design should also consider starvation and ensure that hungry philosophers eventually get scheduled.

## 6. Bugs that are not deadlocks

A deadlock is a liveness failure where participants wait forever. Concurrency can be wrong even when every thread continues to run.

### 6.1 Atomicity violation: check then act

Suppose code checks that an account has enough funds and then withdraws. If those are separate unsynchronized actions, two threads can both pass the check against the same old balance and overdraw it.

```text
balance = 100
A checks balance >= 80 → true
B checks balance >= 80 → true
A subtracts 80 → 20
B subtracts 80 → -60
```

The intended operation (“check and debit”) must be atomic with respect to competing operations: hold one mutex across both steps, or use a suitable atomic transaction/CAS loop. Protect the invariant, not just an individual line.

### 6.2 Order violation: use before initialization

Thread A initializes a shared pointer; thread B dereferences it. If scheduling allows B to run first, it may see null or partially initialized state.

```c
// A                         // B
shared = allocate();         use(shared->field);
shared->field = value;
```

Fix the required order with a synchronization edge: initialize fully before publishing under a mutex, or publish with release semantics and read with acquire semantics; alternatively use a condition variable/event so B waits until initialization is complete. Merely hoping A runs first is not synchronization.

> ⚠️ **Trap:** Atomicity bugs combine steps that must be indivisible; order bugs allow steps to happen in the wrong sequence. A program may have either without deadlocking.

## Interview Q&A

**Q1. What is a race condition?** A result that depends on uncontrolled scheduling/interleaving of conflicting accesses to shared state.

**Q2. What are the three critical-section requirements?** Mutual exclusion, progress, and bounded waiting: exclusive entry, no pointless postponement when entry is available, and a finite bound on overtaking.

**Q3. Why does a simple `busy` flag fail?** The test and set are separate operations, so two threads can both observe false and enter. The compound operation must be atomic.

**Q4. How does Peterson’s algorithm work, and what is its limitation?** Two intent flags plus a `turn` tie-breaker provide the classic two-thread solution under sequential consistency. Modern compilers/CPUs require proper atomic and ordering guarantees; it is not a general production lock.

**Q5. Why not disable interrupts for locks?** User code must not disable system scheduling, and disabling on one CPU does not stop another CPU from accessing shared memory.

**Q6. Compare TAS and CAS.** TAS unconditionally sets a word and returns its old value; CAS updates only when the current value matches an expected value. Both can build locks, but fairness and memory ordering need separate consideration.

**Q7. What fairness property does a ticket lock provide?** Arrival-order service; each waiter has finitely many earlier tickets ahead, giving bounded waiting if holders release.

**Q8. When is spinning useful, and when is blocking useful?** Spin for very short waits when another core can run the holder; block for longer/unpredictable waits or when spinning would starve the holder, especially on one core.

**Q9. Mutex versus semaphore?** A mutex is an ownership lock released by its owner. A semaphore counts permits or signals and can be signaled by another thread. Mutex APIs may provide priority inheritance.

**Q10. Why must condition-variable waits be in a `while` loop?** Mesa wakeups do not transfer the lock, another thread may consume the condition first, and spurious wakeups are possible; recheck the predicate under the mutex.

**Q11. What does `wait(cv, mutex)` do atomically?** It releases the mutex as it puts the caller to sleep, then reacquires the mutex before returning.

**Q12. Why does the semaphore bounded-buffer solution wait on `empty`/`full` before `mutex`?** Waiting for a resource while holding the buffer lock could stop the opposite role from acquiring the lock to create that resource.

**Q13. Why can reader-preference starve writers?** A stream of new readers can keep the reader group active, preventing the writer from obtaining exclusive access.

**Q14. Give the dining-philosopher deadlock trace.** Each philosopher takes the left fork; then each waits forever for the right fork held by the next philosopher, forming circular wait.

**Q15. Distinguish atomicity and order violations.** Atomicity violation splits a multi-step operation that must act as one unit; order violation lets a dependent action occur before its prerequisite, such as dereferencing before initialization.

## Self-check (cover and recall)

- [ ] I can replay the lost-update interleaving and explain why `counter++` is not necessarily atomic.
- [ ] I can define mutual exclusion, progress, and bounded waiting, with one failure scenario for each.
- [ ] I can explain why a flag-only protocol and strict turn-taking each fail a different requirement.
- [ ] I can write Peterson’s two-thread pseudocode and describe its memory-order limitation.
- [ ] I can explain why disabling interrupts is restricted and does not solve multiprocessor locking.
- [ ] I can distinguish TAS, CAS, LL/SC, and fetch-and-add, and explain the ticket lock’s fairness.
- [ ] I can choose spin, blocking, or hybrid locks based on wait length and processor count.
- [ ] I can compare mutex, binary semaphore, and counting semaphore by ownership, purpose, and priority inheritance.
- [ ] I can explain atomic unlock-and-sleep and why condition-variable predicates use `while`.
- [ ] I can describe what a monitor encapsulates and relate it to Java synchronization methods.
- [ ] I can derive both bounded-buffer solutions and explain why semaphore ordering matters.
- [ ] I can compare reader preference with writer preference/fairness and identify starvation.
- [ ] I can give the five-philosopher circular-wait trace and three fixes.
- [ ] I can distinguish and repair atomicity-violation and order-violation bugs.
