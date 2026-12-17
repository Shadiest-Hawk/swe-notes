# 09. I/O Systems, Storage, Disk Scheduling & RAID

> Based on Section 10 and Q18, Q19, Q28 of [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP [I/O Devices](./Resources/ostep/file-devices.pdf), [Hard Disk Drives](./Resources/ostep/file-disks.pdf), [RAID](./Resources/ostep/file-raid.pdf), and [Flash-based SSDs](./Resources/ostep/file-ssd.pdf).

> **Interview TL;DR:** An I/O device is managed through a controller (hardware) and driver (OS software); registers are exposed using port-mapped I/O or memory-mapped I/O. The CPU can poll, sleep until interrupts, or arrange DMA to move bulk data directly between a device and RAM. HDD access time is dominated by seek and rotational delay, so scheduling requests can reduce head movement; SSDs remove mechanical seeks but must manage page writes, block erases, garbage collection, wear, and FTL mappings. RAID combines disks using striping, mirroring, and parity: RAID 0 is fast without redundancy, RAID 1 mirrors, RAID 4/5 use single parity, RAID 6 uses dual parity, and RAID 10 stripes mirrored pairs. Capacity, failure tolerance, and I/O cost depend on the layout and workload; small parity writes commonly cost four physical I/Os.

---

## 1. What the I/O system is responsible for

An operating system must let a program read a keyboard, write a file, send a packet, or print a page without requiring the program to know every controller register or hardware quirk. The I/O subsystem provides that common interface while coordinating devices that differ greatly in speed and behavior.

Think of the OS as a building's reception desk. The caller makes a request in a standard form; a device-specific specialist translates it into the language of one machine. That division is the point of **generality** (one interface for many devices) and **efficiency** (keep hardware busy while avoiding wasted CPU work).

### 1.1 Controllers and drivers: hardware and software partners

- A **device controller** is hardware, often on the device or adapter. It operates the device and exposes control, status, and data registers. A disk controller might accept a block number and transfer data; a network controller handles frames.
- A **device driver** is OS code for a particular controller/device family. It turns a generic OS operation such as `read(file, buffer)` into the controller's command sequence, handles completion/errors, and presents a uniform interface to the rest of the OS.

```text
Application: read(fd, buffer, 4096)
             │ generic system-call interface
             ▼
        OS I/O subsystem ──▶ device driver ──▶ controller registers
                                                   │
                                                   ▼
                                                device
```

The driver is the translator; the controller is the hardware that carries out the instructions. A driver can queue work, set up memory mappings, and respond to interrupts. The controller can report busy/done/error and move data.

> ⚠️ **Trap:** A device driver is not the device controller. One is software managed by the OS; the other is hardware that controls the device.

### 1.2 How the CPU accesses device registers

The CPU and controller need a way to exchange commands and status. Two common approaches are:

| Method | How a register is addressed | What the CPU does | Typical trade-off |
|---|---|---|---|
| **Port-mapped I/O (PMIO)** | A separate I/O address space | Uses special instructions such as `in` / `out` on a port number | Explicit I/O instruction; separate address space |
| **Memory-mapped I/O (MMIO)** | A reserved range of physical addresses | Loads/stores to those addresses as if they were memory | Ordinary load/store syntax; those locations are device registers, not RAM |

With MMIO, an address might mean “write command register” rather than “store a byte in DRAM.” The OS configures mappings and access rules so ordinary programs cannot casually manipulate hardware.

> ⚠️ **Trap:** MMIO addresses look like memory addresses, but the target is a device register. A register read can have side effects and should not be treated like an ordinary RAM read.

## 2. Three ways to transfer I/O data

The key question is what the CPU does while the device is working and who copies the bytes. A small control command and a multi-megabyte transfer should not require the same strategy.

### 2.1 Programmed I/O (polling)

In **programmed I/O**, the CPU itself checks a device status register repeatedly and moves data through device registers.

1. Driver writes a command to the controller.
2. CPU repeatedly reads “busy/ready?” from the status register.
3. When the device is ready, CPU reads or writes the data register.
4. CPU repeats until the operation finishes.

```text
CPU: issue command ─▶ check status ─▶ check status ─▶ ready? ─▶ copy data
Device:             └────────────── doing work ────────────────┘
```

Polling is simple and can have low latency, but if the device takes milliseconds and the CPU checks millions of times, CPU cycles are burned doing no useful work. It can still be the right choice for very fast operations: if completion is imminent, a short poll may cost less than interrupt entry/exit and scheduling another process. Systems may use a hybrid: poll briefly, then sleep or enable interrupts.

> ⚠️ **Trap:** Polling is not always inferior. It wastes CPU for slow devices, but can beat interrupt overhead for a very fast completion.

### 2.2 Interrupt-driven I/O

With **interrupt-driven I/O**, the CPU submits work and runs something else. The controller raises an interrupt request (IRQ) when it needs service or has completed the operation.

1. Driver programs the device command/registers.
2. The calling process blocks or the OS schedules another runnable process.
3. Device works independently.
4. Device raises an IRQ; CPU pauses the current work and runs an interrupt handler.
5. Handler acknowledges the device, records completion, wakes the waiting process, and returns.

This avoids spinning during a long wait. Interrupts have overhead, however: entering the handler, saving state, acknowledging the device, and possibly scheduling work all consume time.

**Interrupt coalescing** addresses a high-rate stream of completions. A fast NIC might receive thousands of packets in a short interval. Interrupting once per packet can consume the CPU in interrupt handling (interrupt livelock), leaving little time for applications. The controller instead waits for a threshold or timer and reports several completions with one interrupt. This improves throughput at the cost of a little additional latency.

> ⚠️ **Trap:** Coalescing does not discard completions; it batches notification. The driver still processes the queued packets or requests.

### 2.3 DMA (Direct Memory Access)

For bulk data, making the CPU copy each byte is wasteful. **DMA** uses a DMA engine/controller to transfer bytes between a device and RAM.

1. OS/driver chooses a RAM buffer and prepares it for device access.
2. CPU programs the DMA engine with the transfer description: **`(src, dst, len)`** (plus direction and device-specific control).
3. DMA engine moves the bytes directly between device and RAM while CPU runs other work.
4. DMA completion triggers an interrupt, usually one for the completed transfer or batch.
5. Driver checks status and makes the data available to the waiting process.

```text
Without DMA: Device ─▶ controller register ─▶ CPU copies each byte ─▶ RAM
With DMA:    Device ─▶ DMA engine ────────────────────────────────▶ RAM
                                      CPU is free; IRQ at completion
```

DMA removes CPU byte-copy work, not all CPU work: the CPU still sets up the transfer, handles completion, and coordinates buffers. Modern systems also need correct cache coherence and memory/IOMMU mapping.

> ⚠️ **Trap:** “DMA without CPU involvement” means the CPU is not moving each byte. The CPU must still configure and complete the operation.

### 2.4 Buffering, caching, and spooling

These terms all involve keeping data temporarily, but they solve different problems.

| Technique | What is held | Why | Example |
|---|---|---|---|
| **Buffering** | Data temporarily in transit | Smooth out speed or size differences; collect partial transfers | Keyboard input line buffer, network receive buffer |
| **Caching** | A copy of data likely to be reused | Avoid repeating a slower access | Recently read file blocks kept in RAM |
| **Spooling** | Whole jobs queued for a device that serves one job at a time | Let producers finish while a slow/shared device works through queued work | Print spooler stores several print jobs on disk |

For printing, the application writes a job to the spool; the printer later consumes it at its own pace. The CPU can continue, and jobs from multiple users can wait in an orderly queue.

> ⚠️ **Trap:** A cache is valuable because it may avoid future I/O; a buffer is about coordinating a current transfer; a spool is a queue of work for a device.

## 3. Hard disk drives: geometry and access time

An HDD stores bits magnetically on spinning **platters**. Each surface has concentric **tracks**, divided into **sectors**. Tracks at the same radius on all platter surfaces form a **cylinder**. A mechanical arm moves read/write heads to the right track; rotation then brings the desired sector under a head.

```text
Top view of one platter                 Side view (same-radius tracks)
   ┌─────────────────┐                    platter 0:  ── track ──
   │  concentric     │                    platter 1:  ── track ──  } cylinder
   │  tracks   •     │  • = spindle       platter 2:  ── track ──
   └─────────────────┘                    one head per surface
```

For a request, the head may need to move (**seek**), wait for the sector to rotate under it (**rotational latency**), and transfer bytes (**transfer time**):

`T_I/O = T_seek + T_rotation + T_transfer`

#### A small numerical example: why random 4 KB can be about 100× slower

Suppose a disk spins at 7,200 RPM, average seek is 8 ms, and sequential transfer rate is 100 MB/s. One rotation takes `60 / 7,200 = 0.00833 s = 8.33 ms`; average rotational wait is half, about `4.17 ms`. A 4 KB transfer takes roughly `0.004 MB / 100 MB/s = 0.04 ms`.

- Random 4 KB: `8 + 4.17 + 0.04 ≈ 12.21 ms`.
- Sequential 400 KB: seek and rotation roughly `12.17 ms`, plus `4 ms` transfer, about `16.17 ms` total.

That example is only about 1.3× for a 100× larger sequential transfer because fixed positioning costs dominate. Compare **per byte**: the 400 KB sequential transfer amortizes its ~12 ms positioning cost across 100 chunks of 4 KB. A run of 100 random 4 KB requests costs about `100 × 12.21 = 1,221 ms`; 400 KB in one sequential request costs ~16 ms: about **76×** faster (and with somewhat larger fixed costs or more scattered seeks, roughly 100×). The important interview idea is not a universal exact ratio: it is that mechanical positioning dominates small random I/O.

> ⚠️ **Trap:** “Random I/O is 100× slower” is a workload-dependent rule of thumb, not a fixed HDD property. State the seek/rotation assumptions and compare equal total bytes.

## 4. Disk scheduling: reduce head travel

If many requests wait, the OS can choose their service order. This matters for HDDs because the arm's movement costs time. We will work all algorithms on one queue so the trade-offs are visible.

**Setup:** cylinders `0..199`; head starts at `53`, moving toward `199`; pending requests in arrival order are `[98, 183, 37, 122, 14, 124, 65, 67]`. Movement is the absolute difference between successive head positions. For SCAN and C-SCAN, reaching the physical end and then reversing/wrapping is counted; LOOK variants stop at the last request in that direction.

### 4.1 FCFS (First Come, First Served)

Serve arrival order. It is fair and simple but can make the arm criss-cross the disk.

```text
53 → 98 (45) → 183 (85) → 37 (146) → 122 (85) → 14 (108)
   → 124 (110) → 65 (59) → 67 (2)
Total = 45+85+146+85+108+110+59+2 = 640 cylinders
```

### 4.2 SSTF (Shortest Seek Time First)

Choose the pending request closest to the current head each time. From 53, the closest is `65` (12), then `67` (2), `37` (30), `14` (23), `98` (84), `122` (24), `124` (2), `183` (59).

```text
53 → 65 (12) → 67 (2) → 37 (30) → 14 (23)
   → 98 (84) → 122 (24) → 124 (2) → 183 (59)
Total = 12+2+30+23+84+24+2+59 = 236 cylinders
```

SSTF greatly reduces movement here. But a stream of requests near the head can repeatedly beat a far-away request, so that distant request may wait a very long time: **starvation**. Also, shortest seek is a local choice and does not promise fairness.

> ⚠️ **Trap:** SSTF means closest to the *current* head, not smallest cylinder number or earliest arrival.

### 4.3 SCAN (elevator)

Move in the current direction, servicing requests on the way; go to the physical end, then reverse. The initial direction is upward.

```text
53 → 65 → 67 → 98 → 122 → 124 → 183 → 199 [reverse] → 37 → 14
Movement: (199−53) + (199−14) = 146 + 185 = 331 cylinders
```

This resembles an elevator: it serves floors along its travel, then turns around. Requests just behind the head wait for the sweep to return.

### 4.4 C-SCAN (circular SCAN)

Serve only while moving upward. At the high end, wrap to cylinder 0 without servicing requests on the downward wrap, then resume upward. This gives requests a more uniform wait relative to a single sweep direction.

```text
53 → 65 → 67 → 98 → 122 → 124 → 183 → 199 → 0 [wrap] → 14 → 37
Movement: (199−53) + (199−0) + (37−0) = 146 + 199 + 37 = 382 cylinders
```

The wrap costs movement, but C-SCAN avoids the shorter/longer waits caused by servicing requests in both directions. “Uniform” is approximate; arrival timing and load still matter.

### 4.5 LOOK and C-LOOK

**LOOK** is SCAN without traveling to the physical edge when no request is there: reverse at the last request. **C-LOOK** is C-SCAN with the same optimization: at the highest pending request, jump to the lowest pending request and continue upward.

```text
LOOK:   53 → 65 → 67 → 98 → 122 → 124 → 183 [reverse] → 37 → 14
        Movement = (183−53) + (183−14) = 130 + 169 = 299 cylinders

C-LOOK: 53 → 65 → 67 → 98 → 122 → 124 → 183 [wrap] → 14 → 37
        Movement = (183−53) + (183−14) + (37−14)
                 = 130 + 169 + 23 = 322 cylinders
```

| Algorithm | Service principle | Total movement in this setup |
|---|---|---:|
| FCFS | Arrival order | 640 |
| SSTF | Closest next request | 236 |
| SCAN | Sweep to physical edge, reverse | 331 |
| C-SCAN | Sweep to edge, wrap, one service direction | 382 |
| LOOK | Sweep only to last request, reverse | 299 |
| C-LOOK | Sweep to last request, wrap to first request | 322 |

> ⚠️ **Trap:** State the endpoint convention when calculating SCAN/C-SCAN. Some textbook traces count the wrap/end travel; some report only request-to-request movement. Here the physical endpoint/wrap distance is included explicitly.

## 5. SSDs: no seek arm, different constraints

A **solid-state drive (SSD)** stores data in flash memory and has no spinning platter or moving head. It avoids HDD seek and rotational delays, so random reads are much faster. But flash has a different write model: it is read and programmed in **pages** (often around 4 KB), while erase happens only for a larger **block** (often 128–256 KB). A programmed page cannot simply be overwritten in place; its containing block must eventually be erased. Erases also consume a limited program/erase (P/E) lifetime.

### 5.1 Flash Translation Layer (FTL)

The OS sees logical block addresses, as if the SSD were a conventional disk. The SSD's **FTL** maps each logical page to a physical flash page. Many FTLs use a log-structured approach: write changed data to a fresh erased page, then update the mapping; the old physical page becomes invalid.

```text
OS logical page 17 ── FTL map ──▶ physical page A (old)
write new value:                 └─▶ physical page B (new)
                                  mapping now points to B; A is invalid
```

This out-of-place update makes writes possible without erasing a whole block first. The cost is that invalid pages accumulate.

### 5.2 Garbage collection and write amplification

When the SSD needs free erased pages, **garbage collection (GC)** selects a block, copies its still-valid pages elsewhere, erases the whole block, and reuses it. Copying valid data adds internal writes beyond what the host requested; that ratio is **write amplification**:

`write amplification = bytes written to flash / bytes written by the host`

If the host writes 4 KB but the SSD must copy 12 KB of live data and then write the 4 KB update, the flash may see 16 KB for 4 KB of host data: amplification `4×`. More free space and well-formed workloads can reduce GC pressure; nearly full devices often have less room to maneuver.

### 5.3 Wear leveling: dynamic and static

Flash blocks tolerate only a finite number of erase/program cycles. **Wear leveling** spreads erase work so a small set of blocks does not wear out first.

- **Dynamic wear leveling** chooses among free blocks when placing new writes, distributing updates.
- **Static wear leveling** can also move cold, rarely changed data out of low-wear blocks, allowing those blocks to participate in future writes and balancing erase counts across the device.

Moving data itself costs writes, so wear leveling is a lifetime/performance trade-off managed by the FTL.

### 5.4 TRIM: tell the drive what is no longer live

When a file is deleted, a filesystem often marks its blocks free in filesystem metadata. Without further information, the SSD may still think the pages contain valid data and preserve them during GC. **TRIM** lets the OS tell the SSD that specified logical blocks no longer contain needed data. The FTL can then avoid copying them and reclaim space sooner.

> ⚠️ **Trap:** TRIM is not itself an erase command and does not necessarily erase the page immediately. It communicates that the data is no longer needed; the SSD reclaims flash later.

## 6. RAID: combine disks for speed, capacity, and availability

**RAID** (Redundant Array of Independent Disks) combines multiple physical disks into a logical array. The goals conflict: striping spreads data to improve parallelism, mirroring duplicates data for redundancy, and parity stores calculated information that can reconstruct missing data with less space than full copies.

### 6.1 Three building blocks

**Striping:** Split consecutive logical blocks across disks (often in chunks/stripes). Multiple disks can serve a large sequential request in parallel. Striping by itself gives no redundancy.

```text
Logical chunks: A0 A1 A2 A3 A4 A5
Disk 0:         A0     A2     A4
Disk 1:            A1     A3     A5
```

**Mirroring:** Store duplicate copies on separate disks. Reads can use either copy; a surviving copy can serve data after a disk fails. The cost is roughly half the raw capacity for a two-way mirror.

**Parity:** For each stripe, store XOR of data blocks. XOR has the useful property `x ⊕ x = 0`, and therefore `A ⊕ (A ⊕ B) = B`. Example: `A=1010`, `B=1100`, so parity `P=A⊕B=0110`. If B is lost, recover it as `A⊕P = 1010⊕0110 = 1100`.

> ⚠️ **Trap:** Parity is not a full duplicate of every data block. It is a relationship among blocks that can reconstruct missing data, usually up to the number of independent parity blocks.

### 6.2 RAID level comparison

Let there be `N` equal disks, each capacity `C`; assume full-stripe sequential work can be parallelized and one disk failure means a failed disk (not a correlated failure). `S` denotes one disk's sequential bandwidth and `R` one disk's random I/O rate. Rates below are idealized upper bounds; controller overhead, workload shape, rebuilds, and contention change real results. Minimum disk counts and layouts matter.

| Level | Layout / minimum | Usable capacity | Disk-failure tolerance | Sequential read / write | Random read / write (small I/O) |
|---|---|---:|---|---|---|
| **RAID 0** | Stripe; `N≥2` | `N·C` | None: any disk loss loses array data | Up to `N·S` / `N·S` | Up to `N·R` / `N·R` |
| **RAID 1** | Two-way mirrors; typically even `N≥2` | `(N/2)·C` | One disk per mirror pair; multiple failures only if no pair loses both copies | Up to `N·S` reads / `(N/2)·S` writes | Up to `N·R` reads / `(N/2)·R` writes |
| **RAID 4** | Block stripe + dedicated parity; `N≥3` | `(N−1)·C` | Any one disk | Up to `(N−1)·S` / about `(N−1)·S` | Up to `(N−1)·R` / parity disk bottleneck; small writes incur 4 I/Os |
| **RAID 5** | Block stripe + distributed parity; `N≥3` | `(N−1)·C` | Any one disk | Up to `(N−1)·S` / about `(N−1)·S` | Up to `N·R` reads / small-write penalty; distributed parity avoids one fixed parity bottleneck |
| **RAID 6** | Distributed dual parity; `N≥4` | `(N−2)·C` | Any two disks | Up to `(N−2)·S` / about `(N−2)·S` | Up to `N·R` reads / heavier parity-write cost (commonly 6 I/Os for a small update) |
| **RAID 10** | Stripe across mirrored pairs; `N≥4`, even | `(N/2)·C` | One per mirror pair; can survive multiple failures if they hit different pairs | Up to `N·S` reads / `(N/2)·S` writes | Up to `N·R` reads / `(N/2)·R` writes |

These are design-level estimates, not guarantees. For example, a single small random write in RAID 5 can serialize on a stripe/parity update, even though a large full-stripe write can calculate new parity without reading old contents. RAID 4 has a fixed parity disk, making it a write hotspot; RAID 5 rotates parity across disks to share that load.

> ⚠️ **Trap:** RAID 1/10 fault tolerance is about *which* disks fail, not just how many. Two failures in the same mirror pair lose that pair's data; two failures in separate pairs may be survivable.

### 6.3 RAID 5 small-write penalty, step by step

Suppose a stripe has data blocks `A`, `B` and parity `P=A⊕B`. To change only A to `A′`, parity must become `P′=A′⊕B`. If the system does not already have the other values cached, the classic read-modify-write sequence is:

1. Read old data `A`.
2. Read old parity `P`.
3. Compute `P′ = P ⊕ A ⊕ A′` (equivalent to `A′⊕B`).
4. Write new data `A′`.
5. Write new parity `P′`.

That is **4 disk I/Os**: two reads plus two writes (the XOR computation is CPU work, not an I/O). The formula `P′=P⊕A⊕A′` allows parity update without reading every other data block. A full-stripe write is different: if all new data blocks are supplied, parity can be computed from them and written without the old-data/old-parity reads.

> ⚠️ **Trap:** The small-write penalty is 4 physical I/Os per logical update, not “four parity disks.” It is two reads and two writes in the classic RAID 5 read-modify-write path.

### 6.4 Choosing a level by the question being asked

- Need maximum usable capacity and speed, and can tolerate losing all data on a single disk failure? **RAID 0** (usually paired with backups elsewhere).
- Need simple duplicate copies and strong random-read performance? **RAID 1**.
- Need parity efficiency and one-disk protection? **RAID 5**, with care around small random writes and rebuild risk.
- Need protection against two disk failures? **RAID 6**, paying another disk of capacity and more parity work.
- Need high I/O performance with mirror redundancy? **RAID 10**, paying half the raw capacity.

> ⚠️ **Trap:** RAID is not a backup. It can keep service available after certain disk failures, but it does not protect against accidental deletion, malware, corruption replicated across copies, or site loss.

## 7. End-to-end picture

An application requests I/O through an OS interface. The driver translates it for a controller, which is reached through PMIO or MMIO registers. Small/fast operations may be polled; longer waits commonly use interrupts; bulk data commonly uses DMA. Buffers, caches, and spools manage different forms of temporary data. An HDD's mechanical positioning makes scheduling useful; an SSD replaces mechanical latency with flash-management work; RAID combines devices with explicit capacity, performance, and failure trade-offs.

## Interview Q&A

**Q1. What is the difference between a device controller and a device driver?**  
The controller is hardware that operates the device and exposes registers; the driver is OS software that translates generic I/O requests into controller commands and handles completion.

**Q2. PMIO vs MMIO?**  
PMIO uses a separate I/O address space and special I/O instructions. MMIO reserves physical address ranges for device registers and accesses them using loads/stores; those addresses target hardware, not ordinary RAM.

**Q3. When is polling useful, and when is it wasteful?**  
Polling is wasteful if the device is slow because the CPU spins. It can be efficient for very fast completion when polling briefly costs less than interrupt handling and scheduling overhead.

**Q4. What is interrupt coalescing?**  
The device batches several completions and raises fewer interrupts, reducing interrupt overhead and the risk of interrupt livelock, with a possible small increase in notification latency.

**Q5. What does DMA do, and what does the CPU still do?**  
DMA transfers bytes directly between a device and RAM after the CPU/driver programs `(src, dst, len)`. CPU still prepares the buffer, configures the transfer, handles completion, and coordinates the process.

**Q6. Distinguish buffering, caching, and spooling.**  
Buffering smooths a transfer; caching keeps reusable data to avoid future I/O; spooling queues complete jobs for a device that processes them later, such as a printer.

**Q7. Why is an HDD random read slow?**  
The head may seek to a track and then wait for rotation. These mechanical delays often dominate the few microseconds needed to transfer a small block: `T_I/O = seek + rotation + transfer`.

**Q8. What is the result of the worked disk scheduling example?**  
For the stated queue and endpoint convention: FCFS 640, SSTF 236, SCAN 331, C-SCAN 382, LOOK 299, C-LOOK 322 cylinders. SSTF minimizes movement here but can starve far requests; C-SCAN aims for more uniform directional waiting.

**Q9. Why does an SSD need an FTL?**  
The OS uses logical block addresses, while flash pages move as data is rewritten. The FTL maps logical pages to physical pages, performs out-of-place updates, and manages invalid pages and block erasures.

**Q10. Explain write amplification and garbage collection.**  
Flash erases whole blocks but programs pages. GC copies still-valid pages out of a block before erasing it; these internal copies add physical writes. Write amplification is flash bytes written divided by host bytes written.

**Q11. What does TRIM tell the SSD?**  
It tells the drive that logical blocks freed by the filesystem no longer contain needed data, so GC need not preserve those pages. It is not an immediate erase command.

**Q12. How does XOR parity recover a lost block?**  
For `P=A⊕B`, if B is lost, `B=A⊕P`, since XORing A twice cancels it (`A⊕A=0`).

**Q13. Compare RAID 0, RAID 1, and RAID 5 capacity and protection.**  
RAID 0 has `N·C` capacity and no protection; RAID 1 with two-way mirrors has `N/2·C` and survives one failure per pair; RAID 5 has `(N−1)·C` and survives any one disk failure.

**Q14. Why does a small RAID 5 write cost four I/Os?**  
Read old data and old parity, calculate new parity using `P′=P⊕A⊕A′`, then write new data and new parity: two reads plus two writes.

**Q15. RAID 5 vs RAID 6?**  
RAID 5 stores one parity block per stripe and tolerates one disk failure; RAID 6 stores two independent parity blocks, tolerates two disk failures, and sacrifices an additional disk's capacity with more parity work.

**Q16. Why isn't RAID a backup?**  
RAID redundancy helps maintain data after certain device failures. It can replicate deletion, corruption, or malware changes and does not provide an independent historical copy or off-site recovery.

## Self-check (cover and recall)

- [ ] I can draw the application → OS → driver → controller → device path and distinguish driver software from controller hardware.
- [ ] I can explain PMIO and MMIO and why an MMIO register is not ordinary RAM.
- [ ] I can narrate polling, interrupt-driven I/O, interrupt coalescing, and DMA step by step, including CPU trade-offs.
- [ ] I can distinguish a buffer, cache, and spool using a print job example.
- [ ] I can name platter, track, sector, cylinder, seek, rotation, and transfer, and use `T_I/O = T_seek + T_rotation + T_transfer`.
- [ ] I can reproduce all six disk scheduling traces, totals, and endpoint assumptions for the sample queue.
- [ ] I can explain SSTF starvation and why C-SCAN seeks more uniform wait across a sweep.
- [ ] I can explain SSD pages vs erase blocks, P/E limits, FTL mapping, garbage collection, write amplification, both forms of wear leveling, and TRIM.
- [ ] I can compute RAID capacity for 0/1/4/5/6/10 from `N` and `C`, and state each level's failure tolerance.
- [ ] I can calculate XOR parity and reconstruct one missing data block.
- [ ] I can explain the RAID 5 small-write path as two reads, XOR work, and two writes; I can distinguish it from a full-stripe write.
- [ ] I can state why RAID is not a backup and name workload assumptions behind ideal throughput estimates.
