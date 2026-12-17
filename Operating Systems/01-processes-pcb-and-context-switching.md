# 01. Processes, PCB, Lifecycle & Context Switching

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP [cpu-intro.pdf](./Resources/ostep/cpu-intro.pdf), [cpu-api.pdf](./Resources/ostep/cpu-api.pdf), [cpu-mechanisms.pdf](./Resources/ostep/cpu-mechanisms.pdf).

> **Interview TL;DR:** A program is a passive executable file; a **process** is its running instance, with a protected address space, execution state, and resources. The kernel tracks each process in a **PCB** so it can pause and resume it, schedule it, and manage its files and memory. Processes move among new, ready, running, blocked, and terminated states; schedulers and queues govern those moves. A **context switch** saves one process's CPU state and restores another's, enabling time sharing at a cost. Unix `fork()` creates a child, `exec()` replaces its program image, `wait()` collects child completion, and `exit()` ends it. Processes cooperate through IPC such as shared memory, pipes, queues, sockets, and signals.

## 1. Program versus process

A **program** is a passive set of instructions and data stored in an executable file. It has no running state and consumes no CPU by itself. A **process** is an instance of a program that the OS has set up to execute. Two processes may run the same executable yet have distinct PIDs, registers, address spaces, and lifetimes.

Think of a recipe versus a cook currently following it: the recipe is stored and inactive; the cook's current ingredients, step, and activity resemble a process's memory, program counter, and execution.

To start a process, the OS creates a process-table entry and PCB, allocates virtual memory, maps or loads executable code and data, creates a user stack and initial arguments/environment, initializes registers and the program counter to the entry point, and makes the process eligible to run. The CPU executes its instructions in user mode; privileged operations go through system calls into the kernel.

| Program | Process |
|---|---|
| Passive executable on storage | Active execution managed by the OS |
| One file may be started many times | Each instance has its own identity and execution state |
| Contains instructions and initial data | Has address space, registers, open resources, and lifecycle |

> ⚠️ **Trap:** “A process is a program in execution” is a useful start, but incomplete. The process includes its execution context and managed resources, not merely the code currently running.

## 2. Process address space

Each process sees a **virtual address space**: addresses that appear private and continuous, while the OS and hardware map them to physical memory pages. A common conceptual layout is:

```text
Higher virtual addresses
┌─────────────────────────────┐
│ Stack                       │ grows downward ↓
│ function frames, locals      │
├─────────────────────────────┤
│                             │
│ free / unmapped space        │
│                             │
├─────────────────────────────┤
│ Heap                        │ grows upward ↑
│ dynamic allocations         │
├─────────────────────────────┤
│ BSS                         │ zero-initialized globals/statics
├─────────────────────────────┤
│ Initialized data            │ initialized globals/statics
├─────────────────────────────┤
│ Text / code                 │ executable instructions
└─────────────────────────────┘
Lower virtual addresses
```

The **text** segment holds instructions (often read-only/shareable). **Initialized data** holds global or static variables with explicit initial values. **BSS** holds uninitialized or zero-initialized globals/statics; it is typically represented compactly in the executable and zero-filled at process setup. The **heap** supports dynamic allocation (for example, `malloc`) and often grows toward higher addresses. The **stack** holds call frames, return addresses, saved registers, and local variables, and commonly grows toward lower addresses. Actual layouts vary by OS, architecture, and security features; heap and stack growth directions are conventions, not universal laws.

Command-line arguments (`argc`, `argv`) and environment strings (`envp`) are commonly placed near the initial user stack at startup, alongside auxiliary startup data. The C runtime uses them before calling `main`.

> ⚠️ **Trap:** The process address space is not a promise that all these bytes occupy one contiguous physical RAM region. Virtual pages may map to scattered physical frames or be absent until needed.

## 3. Process Control Block (PCB)

The **PCB** is the kernel's per-process record. It is like a labeled folder containing enough information to administer the process and resume it after it stops using the CPU. Exact fields differ across operating systems; typical information includes:

| PCB information | Why it is needed |
|---|---|
| PID and often parent/credential identifiers | Identify process, relationships, and permissions |
| Process state | Know whether it is ready, running, blocked, etc. |
| Program counter (PC) | Know which instruction should execute next |
| CPU registers, stack pointer, flags | Restore the precise processor state |
| Memory-management pointers / page-table base | Find and protect the process's address space |
| Open-file table or file-descriptor references; I/O status | Track files, devices, and pending operations |
| Scheduling data: priority, queue links, time slice | Make scheduling decisions |
| Accounting data: CPU time, start time, limits | Measure and enforce resource use |
| Signal, exit, and parent/child bookkeeping | Support process control and completion reporting |

Every process needs such a record because the kernel must distinguish it from others, enforce isolation, schedule it, and preserve state across interrupts and context switches. The PCB is kernel data, not ordinary user memory. Some information may live in related kernel structures rather than one literal struct.

## 4. Lifecycle and state models

The familiar **five-state model** describes the major lifecycle:

```text
          admitted       dispatched
 New ─────────────▶ Ready ─────────────▶ Running ───────▶ Terminated
                       ▲                  │   ▲                exit
                       │                  │   │
          event done   │       preempted  │   │ event/I/O wait
                       └──── Waiting ◀────┘   └──────────────
```

A process is **New** while being created, **Ready** when it can run but awaits CPU time, **Running** while executing on a CPU, **Waiting/Blocked** when it cannot proceed until an event (often I/O) occurs, and **Terminated** after it exits. A blocked process is not merely lower priority: it is not currently eligible to run because the needed event has not happened. A running process may be preempted and returned to Ready; after I/O completion, a blocked process becomes Ready.

A **seven-state model** adds two states for processes temporarily removed from main memory (swapped out):

```text
                 swap out                 swap in
 Ready ─────────────────────▶ Suspended Ready ─────────▶ Ready
   │                                  ▲
   │ dispatch                         │ event complete
   ▼                                  │
 Running ──wait/event──▶ Waiting ──swap out──▶ Suspended Blocked
   │                         ▲                         │
   ├──preempt───────────────▶│                         │ swap in
   └──exit──▶ Terminated     └──event complete────────┘
```

**Suspended Ready** can run but is not resident in RAM; **Suspended Blocked** is both waiting for an event and swapped out. When the event completes for a suspended blocked process, it can become Suspended Ready; it still must be brought back into memory before dispatch. Swapping is a medium-term memory-pressure mechanism; modern systems often page rather than swap an entire process.

> ⚠️ **Trap:** Ready means “waiting for CPU”; blocked means “waiting for an event.” Suspended describes being removed from memory and is an additional dimension, not a synonym for blocked.

## 5. Queues, schedulers, and dispatcher

Processes move through kernel-maintained queues. The **job queue** represents submitted processes in the system; the **ready queue** holds runnable processes waiting for a CPU; **waiting/device queues** hold processes waiting for particular I/O devices or events. Queue names and implementation vary, but the distinction between runnable and event-blocked work is fundamental.

| Component | Main decision or work |
|---|---|
| Long-term scheduler (job scheduler) | Admits jobs into the active system; controls degree of multiprogramming (how many processes compete / reside actively) |
| Short-term scheduler (CPU scheduler) | Chooses the next ready process to run; invoked frequently |
| Medium-term scheduler (swapper) | Suspends and later resumes processes to manage memory pressure and the active mix |
| Dispatcher | Performs the handoff selected by the CPU scheduler: switch context, enter the right mode, resume execution |

**Dispatch latency** is the time needed to stop one process and start another. It is overhead: during the handoff, the CPU is doing kernel work rather than the chosen process's useful application work. The scheduler chooses *who*; the dispatcher carries out *the switch*.

## 6. Context switching: save, select, restore

A **context switch** changes the CPU from executing one process to executing another. A timer interrupt lets the OS regain control even if a process does not voluntarily yield. Hardware transfers execution to a kernel handler; the OS saves enough state to resume the interrupted process, updates its state/queue membership, chooses another runnable process, and restores that process's saved state.

A simplified sequence:

1. A timer, device interrupt, exception, or system call transfers control to a kernel entry point. Hardware switches privilege level and saves a small architecture-defined return frame (such as PC and status) on the kernel stack.
2. The kernel handler saves remaining registers and the stack pointer, completing the interrupted CPU context. This state is associated with the current process's kernel stack and/or PCB.
3. The kernel records why the process stopped and changes its state (for example Running → Ready after preemption, or Running → Waiting for I/O).
4. The scheduler picks a Ready process. If the same process is selected, a full process-to-process switch may be avoided.
5. The kernel changes address-space context as needed (for example loading the next page-table base), updates the current-process pointer, and restores the next process's kernel stack/register context from its PCB-associated state.
6. A return-from-trap/interrupt restores the user register frame and privilege mode. The CPU continues at the next saved instruction of the selected process.

```text
Process A running ──interrupt──▶ kernel saves A context
                                      │ mark A / schedule
                                      ▼
                               select process B
                                      │ restore B context
                                      ▼
Process B running ◀──return-from-trap┘
```

The exact division between hardware-saved state, kernel stack, and PCB is architecture-specific; “save everything directly into the PCB” is an oversimplification. Switching address spaces can disturb the **TLB** (translation lookaside buffer); caches can also become less useful when the new process accesses different data. Tagged TLBs, shared address spaces, and hardware caches reduce or change these costs. Context switching is overhead, though necessary for isolation, responsiveness, and time sharing.

> ⚠️ **Trap:** A mode switch (user ↔ kernel) is not automatically a process context switch. A system call can enter the kernel and return to the same process without scheduling another one.

## 7. Unix process creation and management

### 7.1 `fork()`: create a child

`fork()` creates a child process that begins as a near-copy of the calling process: it has a distinct PID and process state, and initially sees a copy of the parent's address space and inherited open file descriptors. The parent and child continue from the instruction after `fork()`; the return value tells each which path it is on:

```c
pid_t pid = fork();
if (pid < 0) { /* creation failed */ }
else if (pid == 0) { /* child: fork returned 0 */ }
else { /* parent: pid is child's PID */ }
```

It “returns twice” in the sense that there are now two executions resuming from the call, each with its own return value. The parent and child scheduling order is not guaranteed.

Modern systems commonly use **Copy-on-Write (COW)**: parent and child initially share physical pages marked so writes are detected. On a write, the OS creates a private copy of the affected page. This avoids eagerly duplicating all memory when the child may immediately call `exec()`.

### 7.2 `exec()`: replace the process image

The `exec` family loads a new executable into the current process, replacing its old code, data, heap, and stack with a new address space and starting at the new program's entry point. On success, `exec` does not return to the old program. The PID remains the same because this is still the same process identity, now running a different program image. Some attributes (such as descriptors marked close-on-exec) have special handling.

### 7.3 `wait()`, `waitpid()`, and `exit()`

`exit()` ends the calling process and supplies an exit status. `wait()` or `waitpid()` lets a parent collect a child's status; it may block until a matching child exits. A typical shell pattern is `fork()` → child calls `exec()` → parent calls `wait()`.

```text
parent: fork() ──▶ child: exec(command) ──▶ exit(status)
      └────────── wait()/waitpid() ◀────────────┘
```

> ⚠️ **Trap:** `exec()` does not create a child. `fork()` creates the child; `exec()` changes the program running inside a process.

## 8. Zombies and orphans

After a child exits, the kernel releases most of its resources but retains a small process-table record containing its PID and termination status until the parent collects it with `wait()`/`waitpid()`. That exited-but-uncollected child is a **zombie**. It has stopped executing; the retained record lets the parent learn how it ended. If the parent never waits, zombies can accumulate process-table entries.

An **orphan** is a still-running child whose parent exits first. The system reparents it to a designated adopter, traditionally PID 1 (`init`, commonly `systemd` on Linux), or another configured subreaper. The adopter eventually waits for it when it exits, preventing a permanent zombie.

```c
pid_t p = fork();
if (p == 0) {
    /* child work */
    _exit(0);
} else if (p > 0) {
    /* parent should eventually call waitpid(p, &status, 0); */
}
```

| Case | Parent status | Child status | What resolves it? |
|---|---|---|---|
| Zombie | Still exists, has not collected child | Exited; minimal record remains | Parent calls `wait` / `waitpid` |
| Orphan | Exited before child | Still running | Reparenting; adopter later reaps child after exit |

> ⚠️ **Trap:** A zombie is not an orphan and is not using CPU. An orphan is not necessarily a problem; it is reparented. A process can be orphaned while running and later become a zombie until its new parent reaps it.

## 9. Inter-process communication (IPC)

Processes are **independent** if they neither affect nor are affected by other processes. **Cooperating** processes exchange data or coordinate—for example, a shell and command, a producer and consumer, or client and server. IPC gives cooperating processes controlled ways to communicate.

Two broad models:

- **Shared memory:** the OS maps a region into multiple processes. After setup, processes read/write the region directly. It can be fast for large data, but processes must coordinate access (locks, semaphores, atomics) to avoid races and inconsistent data.
- **Message passing:** processes send and receive messages through OS-managed endpoints. It offers clearer boundaries and can work across machines (for network sockets), but copying, buffering, and system-call overhead may cost more.

| IPC mechanism | Relationship / use | Key characteristics |
|---|---|---|
| Anonymous pipe | Commonly related processes | Byte stream, usually one-way; often shell pipelines; endpoints inherited across `fork()` |
| Named pipe (FIFO) | Processes that can name the same filesystem endpoint | FIFO-like byte stream without requiring parent-child relationship; local machine |
| Message queue | Local processes exchanging discrete messages | Kernel buffers messages; preserves message boundaries and may support priorities |
| Unix domain socket | Local processes | Bidirectional socket semantics; can pass credentials or file descriptors on some systems |
| TCP/UDP socket | Processes across a network (or locally) | Client/server endpoint abstraction; TCP is a reliable ordered byte stream, UDP is datagram-based |
| Signals | Notify a process of an event | Small asynchronous notifications, not a general bulk-data channel; handlers and masking matter |
| Shared memory | Processes mapping a common region | High-throughput data sharing after setup; synchronization is the application's responsibility |

Selection depends on whether communication is local or distributed, stream or message oriented, high-volume or event-like, and how much synchronization and isolation are needed.

> ⚠️ **Trap:** Shared memory solves data exchange, not coordination. Two processes can still overwrite each other's updates unless access is synchronized.

## Interview Q&A

**Q1. What is the difference between a program and a process?** A program is a passive executable; a process is an OS-managed running instance with identity, address space, CPU context, and resources.

**Q2. What information does a PCB contain?** Typically PID, state, PC/registers, memory-management pointers, open-file/I/O data, scheduling information, and accounting data; exact representation is OS-specific.

**Q3. Why does the OS need a PCB?** To identify, schedule, protect, account for, and later resume each process.

**Q4. Ready versus blocked?** Ready means able to execute but waiting for CPU; blocked means unable to proceed until an event such as I/O completion.

**Q5. What do the three schedulers do?** Long-term admission controls multiprogramming; short-term picks the next runnable process; medium-term suspends/resumes processes to manage memory pressure.

**Q6. What is dispatch latency?** Time spent handing the CPU from one process to another, during which application work is not advancing.

**Q7. What happens in a context switch?** The kernel saves the old context, updates its state, selects a ready process, restores its context (and address-space context if needed), then returns to execution.

**Q8. Is every system call a context switch?** No. It enters kernel mode, but may return to the same process without scheduling another.

**Q9. Why does `fork()` appear to return twice?** Parent and child both resume after the call: the child receives 0, and the parent receives the child's PID; a negative result signals failure in the parent.

**Q10. What is Copy-on-Write?** Parent and child initially share physical pages; the OS copies a page only when one process writes to it.

**Q11. What does `exec()` do, and does it change PID?** It replaces the calling process's program image and starts the new executable; on success the PID stays the same and the old `exec` call does not return.

**Q12. Zombie versus orphan?** A zombie has exited but has not been waited for; an orphan is still running after its parent exits and is adopted for eventual reaping.

**Q13. Why does a zombie remain in the process table?** Its minimal record preserves PID and exit status until the parent collects them.

**Q14. Compare shared memory and message passing.** Shared memory can move large data efficiently but requires explicit synchronization; message passing offers OS-mediated boundaries and messages, often with extra copying or syscall overhead.

**Q15. Are signals suitable for transferring large data?** No. They are primarily notifications; use pipes, queues, sockets, or shared memory for data.

## Self-check (cover and recall)

- [ ] Explain program versus process and how the OS starts an executable.
- [ ] Draw the address-space layout and describe text, initialized data, BSS, heap, stack, arguments, and environment.
- [ ] Name the main PCB fields and explain why each category exists.
- [ ] Draw the five-state lifecycle and explain each transition; extend it with suspended states.
- [ ] Distinguish job, ready, and device queues; explain all three schedulers and the dispatcher.
- [ ] Narrate a context switch from interrupt through save, scheduling, restore, and return.
- [ ] Explain why a kernel entry is not always a process switch, and identify TLB/cache costs.
- [ ] Trace `fork()` return values, COW, `exec()`, `waitpid()`, and `exit()` in a shell-like flow.
- [ ] Distinguish zombies from orphans and explain who reaps each.
- [ ] Compare independent/cooperating processes and shared-memory/message-passing IPC.
- [ ] Choose an IPC mechanism for a pipeline, local client/server, distributed service, and high-volume shared data.
