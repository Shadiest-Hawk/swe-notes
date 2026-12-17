# Operating Systems — Complete Study & Interview Notes

General Operating Systems study notes built from first principles for deep conceptual understanding and rapid interview revision. Grounded in [`Resources/OS_Full_Notes.pdf`](./Resources/OS_Full_Notes.pdf) (LEC-1–30), [`Resources/OS Complete Notes Shivansh-Vasu.pdf`](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and selected chapters from [*Operating Systems: Three Easy Pieces* (OSTEP)](./Resources/ostep/) by Remzi and Andrea Arpaci-Dusseau.

> **How to read a file:** Start with the **Interview TL;DR**, work through the first-principles explanations and stepped numerical/code traces, review the **Trap** callouts, and finish with **Interview Q&A** + **Self-check (cover & recall)** — cover the answers and explain each one out loud.

---

## Study Roadmap

| # | Module | Topics Covered | Primary Sources |
|---|---|---|---|
| 00 | [Introduction, Types of OS & Kernel Architecture](./00-introduction-types-of-os-and-kernels.md) | Why OS exists (abstraction, arbitration, protection), 10 OS types (batch, multiprogramming, multitasking, multiprocessing, distributed, RTOS, network, mobile, embedded, hypervisors/VMs), user vs kernel mode, trap mechanism, kernel architectures (monolithic, microkernel, hybrid, nano/exo), system calls, spooling/buffering/caching, boot sequence, 32-bit vs 64-bit | `OS_Full_Notes` (Unit 1, LEC-2–7), Shivansh §1 & §11, OSTEP Ch. 2, 6 & VMM |
| 01 | [Processes, PCB, Lifecycle & Context Switching](./01-processes-pcb-and-context-switching.md) | Program vs process, address space layout (text/data/BSS/heap/stack), PCB fields, 5-state & 7-state models, process queues, LTS/STS/MTS & dispatcher, context switching overhead, Unix `fork`/`exec`/`wait`/`exit`, Copy-on-Write, zombie vs orphan processes, IPC (shared memory & message passing) | `OS_Full_Notes` (LEC-4 IPC, LEC-9–11), Shivansh §2, OSTEP Ch. 4–6 |
| 02 | [Threads & Concurrency Models](./02-threads-and-concurrency-models.md) | Thread anatomy (shared vs private state), process vs thread, user-level vs kernel-level threads, multithreading models (M:1, 1:1, M:N), POSIX `pthread` API & lifetime pitfalls, stepped race-condition assembly trace, concurrency vs parallelism, event-based concurrency vs threads | `OS_Full_Notes` (LEC-3, LEC-15), Shivansh §3, OSTEP Ch. 26–27, 33 |
| 03 | [CPU Scheduling Algorithms](./03-cpu-scheduling-algorithms.md) | CPU–I/O burst cycle, preemptive vs non-preemptive, metrics (`CT, TAT, WT, RT`, throughput), worked Gantt charts for FCFS (convoy effect), SJF, SRTF/STCF, Priority (starvation, aging, priority inversion & inheritance), Round Robin, MLQ & MLFQ (5 rules, priority boost), Lottery/CFS intuition, multiprocessor scheduling (affinity, SQMS vs MQMS, work stealing) | `OS_Full_Notes` (LEC-12–14), Shivansh §4, OSTEP Ch. 7–10 |
| 04 | [Process Synchronization & Concurrency Primitives](./04-process-synchronization-and-concurrency.md) | Race conditions, critical section requirements (mutual exclusion, progress, bounded waiting), Peterson's solution & memory ordering, hardware atomics (`TAS`, `CAS`, `LL/SC`, `Fetch-and-Add`/ticket lock), spinlocks vs sleeping locks/futex, mutex vs semaphore, condition variables (`while` vs `if`, Mesa semantics), monitors, Producer-Consumer, Readers-Writers, Dining Philosophers, atomicity & order violations | `OS_Full_Notes` (LEC-16–20), Shivansh §5, OSTEP Ch. 28–32 & Monitors |
| 05 | [Deadlocks: Conditions, Handling & Banker's Algorithm](./05-deadlocks-handling-and-bankers-algorithm.md) | Deadlock vs starvation vs livelock, 4 Coffman conditions, Resource Allocation Graph (single vs multi-instance cycle trap), prevention (breaking each condition, total lock ordering), avoidance (safe vs unsafe state + full stepped Banker's Algorithm walkthrough), detection (Wait-For Graph + matrix algorithm) & recovery, Ostrich algorithm | `OS_Full_Notes` (LEC-21–22), Shivansh §6, OSTEP Ch. 32 |
| 06 | [Memory Management, Allocation & Segmentation](./06-memory-management-allocation-and-segmentation.md) | Memory hierarchy, address binding, logical vs physical addresses, MMU & base/bounds relocation, swapping, fixed vs dynamic partitioning, First/Next/Best/Worst Fit hole traces, coalescing & Buddy Allocator, internal vs external fragmentation, compaction, segmentation & segment tables | `OS_Full_Notes` (LEC-8, 24, 25, 27), Shivansh §7, OSTEP Ch. 13, 15–17 |
| 07 | [Paging, TLB & Virtual Memory](./07-paging-tlb-and-virtual-memory.md) | Paging, PTE bits, bit-level `VPN + Offset` translation & page table size math, TLB hit/miss flow, Effective Access Time (`EAT`), ASID/PCID, multi-level & inverted page tables, demand paging, page fault handling, Copy-on-Write, page replacement traces (FIFO + Belady's anomaly, OPT, LRU, Clock, LFU/MFU), thrashing, Working-Set & PFF | `OS_Full_Notes` (LEC-26, 28–30), Shivansh §8, OSTEP Ch. 18–22 |
| 08 | [File Systems & Disk Space Management](./08-file-systems-and-disk-management.md) | File attributes, operations & access methods, directory structures, Unix inodes (direct + indirect pointers + max file size math), hard vs soft links, VFS & file descriptor / open file tables, on-disk layout & path lookup I/O trace, allocation methods (contiguous, linked/FAT, indexed, extents), crash consistency (`fsck` vs journaling/WAL), FAT32/NTFS/ext4/APFS | Shivansh §9, OSTEP Ch. 39–42 |
| 09 | [I/O Systems, Storage, Disk Scheduling & RAID](./09-io-systems-storage-and-raid.md) | Device controllers & drivers, PMIO vs MMIO, polling vs interrupts (coalescing) vs DMA, buffering/caching/spooling, HDD latency math, worked disk-scheduling traces (FCFS, SSTF, SCAN, C-SCAN, LOOK, C-LOOK), SSD internals (FTL, GC, write amplification, wear leveling, TRIM), RAID 0/1/4/5/6/10 & small-write penalty | Shivansh §10, OSTEP Ch. 36–38, 44 |
| 10 | [OS Security, Protection & Master Interview Cheatsheet](./10-os-security-protection-and-interview-cheatsheet.md) | Protection vs security, CIA triad, least privilege, TCB, protection rings, Access Matrix, ACLs vs capabilities (Confused Deputy), Unix permissions & `setuid`, authentication & salted hashing, buffer overflow defenses (ASLR, NX, canaries), TOCTOU, DoS/fork bombs, malware taxonomy, master formulas & top 12 interview traps | Shivansh §12–13, OSTEP Ch. 53–55 |

---

## Suggested Study Order

For a complete first pass, read in order (**00 → 10**):

1. **Core Virtualization (CPU):** `00` → `01` → `02` → `03`
2. **Concurrency & Deadlocks:** `04` → `05`
3. **Memory & Virtual Memory:** `06` → `07`
4. **Persistence & I/O:** `08` → `09`
5. **Security & Rapid Final Review:** `10`

### Targeted Interview Revision Map

- **"Process vs thread, `fork()`, context switch, IPC"** → `01`, `02`
- **"CPU scheduling & Gantt charts"** → `03`
- **"Mutex vs semaphore, Producer-Consumer, Dining Philosophers"** → `04`
- **"Deadlocks, Coffman conditions, Banker's Algorithm"** → `05`
- **"Fragmentation, segmentation, paging, TLB, Belady's anomaly, thrashing"** → `06`, `07`
- **"Inodes, hard vs soft links, journaling, disk scheduling, SSDs, RAID"** → `08`, `09`
- **"Security, ACLs vs capabilities, last-minute formulas & traps"** → `10`

---

## Resources

- **Primary Lecture Notes:** [`Resources/OS_Full_Notes.pdf`](./Resources/OS_Full_Notes.pdf)
- **Complete Concise Notes & 40 Q&A:** [`Resources/OS Complete Notes Shivansh-Vasu.pdf`](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf)
- **OSTEP Chapters (Remzi & Andrea Arpaci-Dusseau):** [`Resources/ostep/`](./Resources/ostep/) — 39 downloaded chapters covering CPU virtualization, concurrency, memory virtualization, persistence, I/O, security, and VMMs.
