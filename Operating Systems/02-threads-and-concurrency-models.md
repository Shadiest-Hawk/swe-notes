# 02. Threads & Concurrency Models

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP [threads-intro.pdf](./Resources/ostep/threads-intro.pdf), [threads-api.pdf](./Resources/ostep/threads-api.pdf), [threads-events.pdf](./Resources/ostep/threads-events.pdf).

> **Interview TL;DR:** A process is a running program with its own address space and resources; a thread is one path of execution inside that process. Threads in one process share code, globals, heap and open files, but each needs its own registers, program counter, stack and thread-local state. Sharing makes threads cheaper and useful for responsive I/O-bound programs and multi-core parallel work, but unsynchronized shared writes create races. Kernel threads can run simultaneously on multiple cores; user-level threads need kernel support or multiplexing to do so. Event loops handle many ready I/O operations on one thread without locks, but must avoid blocking calls and explicitly preserve state across asynchronous operations.

---

## 1. What is a thread, and why have them?

A **thread** is the smallest independently schedulable path of CPU execution within a process. Think of a process as a workshop: it owns the building, tools and materials; threads are workers following separate instruction sequences while using those shared resources.

A process can have one thread (the traditional picture) or many. Every thread executes instructions, pauses, resumes and may wait for I/O. The operating system scheduler decides when a runnable thread gets CPU time. “Lightweight” means threads usually share a process's resources instead of needing a separate protected address space; it does not mean they are free or have no state of their own.

Four common motivations:

1. **Responsiveness:** a user interface can keep drawing and responding while another thread loads a file or performs a calculation. A server can wait for one client's I/O while other work proceeds.
2. **Resource sharing:** cooperating tasks can use the same in-memory objects and open files directly. This is convenient, though shared mutable data requires synchronization.
3. **Lower overhead:** creating a thread and switching between threads in one process often costs less than creating processes or switching address spaces. Exact costs depend on the OS and workload.
4. **Multi-core parallelism:** separate runnable threads can execute at the same time on separate cores, if the OS and hardware permit it.

> ⚠️ **Trap:** Concurrency means tasks make progress during overlapping time intervals; it does not promise literal simultaneous execution. Parallelism is simultaneous execution on multiple processing units.

---

## 2. Thread anatomy: shared process resources, private execution state

A process supplies the shared environment; each thread needs its own execution context. If two workers shared one program counter and one stack, one could overwrite where the other should resume or corrupt its temporary variables. So the OS keeps execution state per thread while mapping threads into one process address space.

### 2.1 One thread vs several

```text
Single-threaded process                 Multi-threaded process
+---------------------------+           +--------------------------------+
| Code / Text               |           | Code / Text (shared)            |
| Global data / BSS          |           | Global data / BSS (shared)       |
| Heap                      |           | Heap (shared)                    |
|                           |           |                                  |
| Stack: thread 1            |           | Stack T1     Stack T2     Stack T3|
| Registers + PC: thread 1    |           | Registers/PC  Registers/PC ...   |
+---------------------------+           +--------------------------------+
           one execution path                      one address space
```

Conceptual process address space (addresses grow upward in this simplified drawing):

```text
                 SINGLE THREAD                 MULTIPLE THREADS
 high addresses  +------------------+          +-------------------------+
                 | stack (T1)       |          | stack T2 | stack T1      |
                 | grows downward   |          | private  | private       |
                 +------------------+          +-------------------------+
                 |                  |          |                         |
                 |       heap       |          | shared heap              |
                 | grows upward     |          |                         |
                 +------------------+          +-------------------------+
                 | BSS / globals    |          | shared BSS / globals     |
                 +------------------+          +-------------------------+
                 | code / text      |          | shared code / text       |
 low addresses   +------------------+          +-------------------------+
```

The diagram is conceptual: actual layouts, stack direction and memory mappings vary. Each thread has a **private stack** for call frames, local variables and return addresses, plus its own **program counter (PC)** and CPU register values. A thread also has an identity and thread-local storage (TLS), commonly including a thread-specific `errno` value. Code, global/static data (including BSS), heap allocations, process ID, address space and open file descriptors are generally shared among threads of a process. A descriptor refers to a process resource; threads can use it concurrently, subject to API semantics and synchronization needs.

> ⚠️ **Trap:** A local variable is usually on a thread's stack, but a pointer to shared heap/global memory can still make the value shared. “Local variable” alone does not prove thread safety.

---

## 3. Process vs thread

A **process** is a resource container with a protected virtual address space. A **thread** is an execution sequence that runs within such a container. Creating another process typically establishes a separate address space; creating another thread typically adds a new execution context to an existing one.

| Dimension | Process | Thread in a process |
|---|---|---|
| Memory isolation | Separate virtual address space by default | Shares its process address space with peer threads |
| Private execution state | Has at least one thread and its state | Own PC, registers, stack, thread ID and TLS |
| Creation cost | Usually higher: OS establishes process resources and address-space structures | Usually lower: reuses process resources, but still allocates/schedules thread state and stack |
| Context switch | May switch address spaces; can involve address-space/TLB effects (often mitigated by tagged TLBs and caching) | Same address space, so usually avoids changing address-space identity; still saves/restores registers and scheduler state |
| Communication | IPC such as pipes, sockets, shared memory or message queues; boundaries require explicit mechanisms | Shared memory is directly addressable; coordination and data-race control are required |
| Failure blast radius | A process crash is usually contained from other processes, though shared resources can still be affected | A fatal error or memory corruption can damage the whole process; an unhandled fatal fault commonly terminates it |
| Typical fit | Isolation, independent services, security boundary | Closely cooperating tasks and concurrent work within one application |

“Usually” matters: process creation may use copy-on-write, threads can have expensive setup, and hardware/OS features affect switch costs. Neither abstraction is universally faster.

> ⚠️ **Trap:** Threads are not “processes without memory.” Each thread has private execution state; it is the address space and many resources that are shared.

---

## 4. User-level and kernel-level threads

A thread can be represented and scheduled in user space, by the kernel, or through a combination.

| Property | User-level threads (ULTs) | Kernel-level threads (KLTs) |
|---|---|---|
| Who schedules? | Runtime/library in the process chooses which user thread runs | OS kernel schedules each kernel-visible thread |
| Switch | Can be very quick: runtime switches saved user state without a kernel scheduling operation | Requires kernel scheduling involvement; typically more overhead than a user-only switch |
| Blocking syscall | In a many-to-one setup, a blocking syscall can block the single underlying kernel thread, stopping every ULT in that process | Calling thread can block while other kernel threads remain runnable |
| Multi-core execution | Many ULTs mapped to one KLT cannot execute simultaneously on multiple cores | Multiple KLTs can execute simultaneously on multiple cores |
| Control | Runtime can implement application-specific scheduling | Kernel provides preemption and schedules across system-wide work |

Walkthrough: suppose a process has three ULTs, A, B and C, all mapped onto one kernel thread. A calls a blocking `read()`. The kernel sees that one kernel thread waiting; it cannot run B or C on that same blocked kernel thread. The whole process appears stalled. With three kernel threads, only A needs to wait; the scheduler can run B or C.

ULTs can still be useful for very large numbers of lightweight tasks, especially when runtime I/O is nonblocking or uses async facilities. Modern runtimes often combine user-level tasks with a pool of kernel threads; this avoids the simplistic one-kernel-thread limitation.

---

## 5. Multithreading mapping models

The model describes how user-visible threads map onto kernel-schedulable threads.

| Model | Mapping | Main advantage | Main limitation |
|---|---|---|---|
| Many-to-One (N:1) | Many user threads → one kernel thread | Cheap user-space scheduling | One blocking syscall can stall all; no true multi-core execution for those threads |
| One-to-One (1:1) | Each user thread → one kernel thread | Blocking one does not stop peers; can use multiple cores | Kernel thread creation and scheduling have cost; OS may limit scale |
| Many-to-Many (M:N) | Many user threads → a pool of kernel threads | Runtime multiplexes many tasks while retaining parallelism and blocking tolerance | Runtime and OS coordination are more complex |

Linux with NPTL (Native POSIX Threads Library) and standard Windows threading use the one-to-one model for ordinary threads. Green-thread/task runtimes such as Go goroutines and Erlang processes provide lightweight user-level concurrency scheduled over OS threads; these are runtime tasks, not necessarily one kernel thread per goroutine/process. Implementations evolve, so distinguish the conceptual model from a particular version's internals.

> ⚠️ **Trap:** “Many-to-many” describes a mapping strategy, not simply “many threads.” A system with many user tasks all mapped one-to-one is still 1:1.

---

## 6. Thread APIs and practical pitfalls

POSIX threads (pthreads) expose operations such as `pthread_create()` and `pthread_join()`. Creation asks the runtime/OS to start a function on a new thread; joining waits for that thread to finish and collects its result. The main thread is itself a thread and can join workers.

Conceptual flow:

```text
main: prepare stable argument -> pthread_create(worker, &arg)
worker: read argument -> do work -> return result
main: pthread_join(worker, &result) -> safely use completed result
```

A joinable thread retains completion information until joined. A **detached** thread releases its join-related resources automatically on completion, but cannot later be joined. Detach only when the caller truly does not need to wait for or collect the result; detachment is not a way to make shared data safe.

### 6.1 Lifetime bug: returning a pointer to a local

```c
void *worker(void *unused) {
    int answer = 42;       // lives on this thread's stack
    return &answer;        // invalid after this function returns
}
```

The returned address points into a stack frame that no longer exists. The caller may observe overwritten data or undefined behavior. Safer approaches include allocating result storage with a lifetime that extends beyond the function, storing into caller-owned memory whose lifetime is guaranteed through `pthread_join()`, or returning a small integer via the API's supported conventions. Ownership and cleanup must be explicit.

### 6.2 Race bug: loop variable reused

```c
for (int i = 0; i < n; i++)
    pthread_create(&t[i], NULL, worker, &i); // all may read the same changing i
```

The loop updates `i` while workers may not yet have read it. They can see repeated, unexpected or out-of-range values. Give each worker a distinct stable argument object (for example, an array of `n` argument records) and keep it alive until each worker has consumed it or finished.

> ⚠️ **Trap:** Passing an argument's address is not the same as passing a snapshot of its value. Ask who owns the memory and how long it remains valid.

---

## 7. Concurrency: why shared state needs synchronization

When threads share writable memory, the order of their operations can vary. The scheduler may pause a thread between machine instructions. A source-level statement that looks indivisible is not necessarily one indivisible CPU operation.

Consider two threads both executing `counter = counter + 1`, starting with `counter = 0`. A compiler might implement each increment as load, add, store:

```text
Thread A                         Thread B
load counter -> register (0)
                                 load counter -> register (0)
add 1 -> register (1)
                                 add 1 -> register (1)
store register -> counter (1)
                                 store register -> counter (1)
```

Both increments happened in source code, but the final value is `1`, not `2`: each thread read the same old value and the later store overwrote the earlier one. This is a **race condition**: outcome depends on timing/interleaving. A **data race** is the narrower language-level condition of conflicting unsynchronized accesses, at least one a write; in languages such as C and C++, a data race can make behavior undefined.

The usual fix is to protect the **critical section**—the code that reads/modifies shared state—with a mutex or another suitable synchronization primitive. An atomic increment can make this particular operation indivisible. Choose the tool based on the full invariant: making one counter update atomic does not automatically protect related data or multi-step logic.

> ⚠️ **Trap:** “It worked on my machine” does not establish correctness. A different schedule, compiler optimization or processor can expose the interleaving.

---

## 8. Concurrency, parallelism, threads and event loops

**Concurrency** is about structuring multiple tasks so they can make progress over overlapping periods. **Parallelism** is execution at the same instant on different cores or processors. A single-core system can interleave concurrent threads without running them in parallel.

An alternative to using many threads for I/O-heavy work is **event-based concurrency**. One thread waits for readiness notifications from many file descriptors and handles whichever is ready. `select()` and `epoll` are examples of readiness-notification interfaces; they say which descriptors can make progress without waiting. Nonblocking or asynchronous I/O is needed where an operation itself could otherwise block.

| Concern | Thread-based design | Single-thread event loop |
|---|---|---|
| Basic idea | Each task/request may run on a thread; OS switches among them | One loop handles ready events and advances tasks cooperatively |
| Shared-state locks | Needed when threads access shared mutable state concurrently | Often unnecessary for state used only by that one loop thread |
| Blocking I/O | A waiting thread can leave other threads runnable | A blocking call stalls the entire event loop |
| Multi-core scaling | Multiple kernel threads can run in parallel; synchronization becomes important | One loop thread uses one core; multiple loops/workers reintroduce synchronization at shared boundaries |
| State management | Call stack naturally retains local state while a thread waits | Must save state explicitly across callbacks/async completion (often called continuation/state-machine style) |
| Programming feel | Straight-line code is intuitive, but races and locks are challenging | Scheduling is explicit, but callbacks/state transitions can be harder to follow |

Stepped event-loop walkthrough: (1) register sockets of interest; (2) wait in `select()`/`epoll`; (3) process only descriptors reported ready; (4) return to the loop rather than waiting on a slow operation. If a handler performs a blocking disk read, step 4 never happens until that read finishes, so all clients wait. Async I/O or a worker-thread pool can handle such work, with completion sent back as another event.

> ⚠️ **Trap:** “Single-threaded means no synchronization problems” is only true for state confined to that thread. Signals, callbacks from other threads, shared memory, or adding multiple event loops can reintroduce concurrency concerns.

Neither design wins universally. Threads make blocking workflows and multi-core use straightforward, but shared mutable state and large thread counts can be costly. Event loops can manage many I/O connections efficiently, but require nonblocking discipline and careful state tracking. Hybrid systems are common.

---

## Interview Q&A

**Q1. What is a thread?** An independently schedulable execution path inside a process, with its own PC, registers and stack, while sharing many process resources.

**Q2. What do threads in one process share?** Typically code, globals/BSS, heap, address space, process ID and open file descriptors. They retain separate execution state and TLS.

**Q3. Why use threads?** Responsiveness, direct resource sharing, typically lower creation/switch overhead than processes, and multi-core parallelism.

**Q4. Compare process and thread isolation.** Processes usually have separate address spaces; threads in one process share an address space, so a thread's memory corruption can affect peers.

**Q5. Why can thread switches be cheaper?** Threads in the same process usually keep the same address-space mapping, avoiding a process address-space switch, though register and scheduler state still change.

**Q6. What happens when a ULT blocks in an N:1 model?** Its only underlying kernel thread blocks, so all user threads multiplexed over it stop making progress.

**Q7. Which mapping uses multiple cores?** 1:1 can schedule multiple kernel threads on multiple cores; M:N can as well when its runtime has multiple kernel threads. N:1 cannot run its user threads simultaneously on multiple cores.

**Q8. What is the difference between concurrency and parallelism?** Concurrency is overlapping progress; parallelism is simultaneous execution.

**Q9. Why can two increments produce one?** Each thread can load the same old counter, increment its private register and store the same result, losing one update.

**Q10. What are `pthread_join()` and detach for?** Join waits for a joinable thread and collects completion; detach arranges automatic release of join-related resources when it exits, without a later join.

**Q11. Why is returning a local variable's address unsafe?** The local lives in the worker's stack frame, which ceases to be valid when the function returns.

**Q12. Why is passing `&i` from a thread-creation loop unsafe?** Workers share the address of a loop variable that changes and may outlive the variable; use stable, distinct argument storage.

**Q13. What is the event-loop blocking trap?** One blocking call stops the sole event-loop thread, preventing it from serving every other ready event.

**Q14. Do event loops eliminate synchronization?** A single loop thread can avoid locks for state confined to it; parallel loops or other concurrent access require synchronization.

## Self-check (cover and recall)

- [ ] Define process, thread, concurrency and parallelism without mixing them up.
- [ ] Name the four motivations for threads and explain each with an example.
- [ ] Draw a process address space and mark shared regions versus per-thread stacks/registers/PC.
- [ ] Compare process and thread isolation, creation, switching, communication and failure impact.
- [ ] Explain ULT vs KLT and walk through why a blocking syscall stalls N:1 threads.
- [ ] Reproduce the N:1, 1:1 and M:N mapping table and identify the trade-offs.
- [ ] Explain `pthread_create`, `pthread_join` and detach at a conceptual level.
- [ ] Diagnose the dangling stack pointer and shared loop-variable argument bugs.
- [ ] Recreate the load/add/store interleaving that loses a counter increment.
- [ ] Explain when locks/atomics are needed and why atomicity of one operation may not protect an invariant.
- [ ] Compare event loops with threads, including `select`/`epoll`, blocking I/O, state management and multi-core scaling.
