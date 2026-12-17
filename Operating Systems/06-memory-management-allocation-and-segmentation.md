# 06. Memory Management, Allocation & Segmentation

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP chapters [13: Address Spaces](./Resources/ostep/vm-intro.pdf), [15: Address Translation](./Resources/ostep/vm-mechanism.pdf), [16: Segmentation](./Resources/ostep/vm-segmentation.pdf), and [17: Free-Space Management](./Resources/ostep/vm-freespace.pdf).

> **Interview TL;DR:** Memory management gives each process usable memory while controlling where its data lives and what it may access. A CPU-generated logical address is translated to a physical RAM address: binding may happen at compile, load, or execution time, and runtime translation lets an MMU apply relocation and bounds protection. Contiguous allocation is simple but creates internal waste in fixed partitions and external holes in dynamic partitions; first/next/best/worst fit choose among holes, while splitting, coalescing, compaction, and buddy allocation manage free space. Segmentation gives code, heap, and stack meaningful independently protected regions; translate `<segment, offset>` with a table base and limit, rejecting an invalid offset. It avoids forcing unlike regions into one fixed-size allocation, but variable-sized segments still fragment physical memory—paging is the next step.

---

## 1. Memory: a hierarchy, not a single bucket

A computer keeps data in several places because no one storage technology is simultaneously fastest, largest, and cheapest. The CPU needs a tiny amount of data immediately; programs and files need much more space, even if reaching it takes longer.

| Level (near CPU to far) | Typical contents | Relative speed | Capacity | Cost per byte | Volatile? |
|---|---|---|---|---|---|
| Registers | Current operands, instruction state | Fastest | Tiny | Highest | Yes |
| L1 cache | Most immediate recently used data/instructions | Extremely fast | Tiny | Very high | Yes |
| L2 cache | Larger nearby working set | Very fast | Small | High | Yes |
| L3 cache | Shared, larger cache on many processors | Fast, slower than L1/L2 | Larger | Lower than upper caches | Yes |
| Main memory (RAM) | Running processes and active data | Much slower than cache | GBs | Lower | Yes |
| Secondary storage (SSD/HDD) | Files, programs, swap area | Much slower than RAM | Very large | Lowest | No |

**Volatile** means contents disappear when power is lost. Registers, caches, and RAM are volatile; SSDs and hard disks are non-volatile. The exact latency and capacity depend on the machine, but the ordering is the key: closer to the CPU is faster and smaller, and typically more expensive per byte.

Analogy: keep the current sentence on a notepad (registers), the open book on the desk (cache), the rest of the working books on a shelf (RAM), and the library archive downstairs (storage). You can keep more in the archive, but fetching it costs time.

> ⚠️ **Trap:** “Memory” in an OS question may mean RAM specifically, or the entire hierarchy. Be precise: a process's immediate execution memory is generally resident in RAM; its executable and files persist on secondary storage.

---

## 2. Address binding: from a program's view to a real location

### 2.1 Logical and physical addresses

A program is written as though its instructions and data occupy an address space of their own. An address produced by the CPU in that view is a **logical address** (also called a **virtual address** in modern systems). The actual location in RAM is a **physical address**. A translation mechanism maps one to the other.

Think of a hotel room number as the logical address: it identifies a room within a guest's mental map. The building's map coordinates are the physical address. Different guests can each have a “room 20” in their own map, while the hotel maps each to a distinct real room.

### 2.2 When is the mapping decided? Address binding

| Binding time | How it works | When it is useful | Limitation |
|---|---|---|---|
| Compile time | If the final memory location is known, compiler emits absolute addresses | Fixed, known placement | Moving the program requires recompilation |
| Load time | Compiler emits relocatable addresses; loader chooses a starting location and adjusts them | Program may load at different places | Once loaded, relocation is generally fixed |
| Execution time | Hardware translates each address as instructions run | Process can move while running; supports protection and flexible placement | Requires translation hardware and OS support |

### 2.3 MMU and base-and-bounds (dynamic relocation)

The **Memory Management Unit (MMU)** is hardware on the address path. With a simple base-and-bounds scheme, the OS loads two protected registers for the running process:

- **Base**: physical start address of the process's allocated region.
- **Bounds** (or limit): size of that region, hence the largest valid logical range is `0` through `bounds - 1`.

For every CPU-generated logical address `a`, the MMU checks `a < bounds`. If true, it computes `physical = base + a`; otherwise it raises a hardware exception and the OS handles the fault. Example: base `14000`, bounds `4000`, logical `250` maps to physical `14250`; logical `4000` is invalid because the upper bound is exclusive.

```text
CPU logical address a
        │
        ▼
   Is a < bounds? ── no ──▶ protection fault / OS
        │ yes
        ▼
physical address = base + a ──▶ RAM
```

The OS alone can set these registers in privileged mode. Each process gets its own pair during a context switch. This both relocates the process (it need not know its RAM starting point) and isolates it (an address outside its region cannot reach another process or the kernel).

> ⚠️ **Trap:** Base-and-bounds does not make every address valid: the bounds check happens before adding the base. Nor should a program add the base itself; its pointers are logical addresses.

### 2.4 Swapping: whole process versus pages

**Swapping** in the classic contiguous-allocation model means moving an entire process image from RAM to a reserved disk area called **swap space**, then bringing it back later. This frees RAM for another process, but disk is far slower than RAM, so heavy swapping can make a system crawl.

Modern virtual-memory systems commonly move individual **pages** between RAM and backing storage instead. A process can remain partly resident: only the page needed now must be brought in. This is often called paging/swapping at page granularity; it is distinct from the older whole-process swap-out model.

> ⚠️ **Trap:** “Swapping” is used loosely. State the unit being moved—whole process or page—and the backing store. A page fault is not necessarily a whole-process swap.

---

## 3. Contiguous allocation: give each process one run of RAM

In contiguous allocation, a process occupies one continuous interval of physical memory. The OS must reserve space for itself and choose a free interval (a **hole**) large enough for each process. This is easy to picture and fast to translate with a base, but the layout becomes difficult as processes arrive and leave.

### 3.1 Fixed partitions

The OS divides RAM into a fixed number of partitions at startup. Partitions may be equal-sized or unequal-sized; each can contain at most one process.

If a 100K partition holds a 65K process, 35K inside that reserved partition is unusable by another process: **internal fragmentation**. A process larger than the largest partition cannot be loaded even if total free RAM is sufficient. The number of simultaneous processes is capped by the number of partitions, so small partitions or poor size matching can lower multiprogramming.

```text
RAM: | OS | partition 1: process 65K + 35K waste | partition 2: process | free |
```

Unequal partitions can better match a mix of small and large jobs, but they do not remove the one-process-per-partition constraint or internal waste.

### 3.2 Dynamic partitions

Instead, carve a hole to fit each arriving process. A 65K process gets about 65K, so there is little or no unused space *inside* its allocation. But when processes exit, their spaces leave holes between live processes. Those scattered holes are **external fragmentation**: free memory exists, but may not form one large enough contiguous interval.

| | Internal fragmentation | External fragmentation |
|---|---|---|
| Where is the waste? | Inside an allocated block | Between allocated blocks, in separated free holes |
| Typical cause here | Fixed partition larger than its process | Variable-sized allocations and deallocations |
| Can another process use the waste directly? | No; the block belongs to the allocation | Only if a hole is large enough, or holes are reorganised |

> ⚠️ **Trap:** “Total free memory is enough” does not prove a dynamic contiguous request can fit. The largest individual hole must be large enough.

---

## 4. Choosing a hole: four allocation strategies

Suppose free holes, in address order, are `[100K, 500K, 200K, 300K, 600K]` and processes arrive as `[212K, 417K, 112K, 426K]`. When a process uses part of a hole, the unused remainder stays free as a smaller hole (**splitting**). To make the walkthrough reproducible, the lists below show remaining hole sizes in their original positions; `—` means a fully consumed hole. Next Fit resumes searching immediately after its previous placement and wraps around if needed.

### 4.1 First Fit: first sufficient hole from the beginning

For each process, scan from the start and take the first hole large enough.

| Request | Choice | Hole sizes after placement |
|---|---:|---|
| Start | — | `[100, 500, 200, 300, 600]` |
| 212K | 500K (position 2) | `[100, 288, 200, 300, 600]` |
| 417K | 600K (position 5) | `[100, 288, 200, 300, 183]` |
| 112K | 288K (position 2) | `[100, 176, 200, 300, 183]` |
| 426K | No fit | `[100, 176, 200, 300, 183]` |

The 426K request fails although total free space is 959K: no single hole reaches 426K.

### 4.2 Next Fit: first sufficient hole from the last placement

Continue scanning from where the previous search succeeded, rather than restarting at the beginning.

| Request | Choice | Hole sizes after placement |
|---|---:|---|
| Start | — | `[100, 500, 200, 300, 600]` |
| 212K | 500K (position 2) | `[100, 288, 200, 300, 600]` |
| 417K | 600K (position 5) | `[100, 288, 200, 300, 183]` |
| 112K | 288K (position 2, after wrap) | `[100, 176, 200, 300, 183]` |
| 426K | No fit | `[100, 176, 200, 300, 183]` |

Here the choices happen to match First Fit. On other layouts Next Fit can differ because it does not repeatedly favor low-address holes.

### 4.3 Best Fit: smallest sufficient hole

Choose the hole that leaves the least remainder after placement. This requires finding the smallest adequate hole (often a full scan unless holes are indexed).

| Request | Choice | Hole sizes after placement |
|---|---:|---|
| Start | — | `[100, 500, 200, 300, 600]` |
| 212K | 300K (position 4) | `[100, 500, 200, 88, 600]` |
| 417K | 500K (position 2) | `[100, 83, 200, 88, 600]` |
| 112K | 200K (position 3) | `[100, 83, 88, 88, 600]` |
| 426K | 600K (position 5) | `[100, 83, 88, 88, 174]` |

All four fit. Best Fit can create many tiny unusable remainders, so “best” is a policy name, not a guarantee of best long-term performance.

### 4.4 Worst Fit: largest available hole

Choose the largest hole each time, hoping the remainder stays useful.

| Request | Choice | Hole sizes after placement |
|---|---:|---|
| Start | — | `[100, 500, 200, 300, 600]` |
| 212K | 600K (position 5) | `[100, 500, 200, 300, 388]` |
| 417K | 500K (position 2) | `[100, 83, 200, 300, 388]` |
| 112K | 388K (position 5) | `[100, 83, 200, 300, 276]` |
| 426K | No fit | `[100, 83, 200, 300, 276]` |

| Strategy | Search rule | Common trade-off |
|---|---|---|
| First Fit | First adequate hole from start | Simple, often quick; low-address area can become cluttered |
| Next Fit | First adequate hole from last position | Spreads search; may skip a good early hole until wrap |
| Best Fit | Smallest adequate hole | Minimises immediate leftover; may create tiny fragments and scan more |
| Worst Fit | Largest hole | Leaves a large remainder initially; can consume large flexible holes |

> ⚠️ **Trap:** Do not confuse Best Fit with “the hole closest in size” if it is too small. A strategy may select only a hole that satisfies the request.

### 4.5 Splitting, coalescing, and compaction

**Splitting** turns a selected hole of size `H` into an allocated block of size `P` plus a free remainder `H - P`. **Coalescing** joins adjacent free holes when a process leaves: holes of 40K and 60K separated only by a now-freed 20K block can become one 120K interval. Coalescing reduces external fragmentation but cannot combine non-adjacent holes across live processes.

**Compaction** moves live processes so separated holes collect into one large hole. For example, holes of 100K, 120K, and 80K may become one 300K hole after moving allocations together. This is expensive: potentially large amounts of memory are copied, addresses/relocation data must remain correct, and processes may need to pause. It requires relocatable execution (or equivalent support).

> ⚠️ **Trap:** Coalescing only combines neighboring free regions; compaction moves allocated regions. They are not synonyms.

### 4.6 Buddy allocator

The **buddy system** manages memory in blocks whose sizes are powers of two. For a request of 100K, the allocator rounds to a suitable block—typically 128K—then repeatedly splits a larger block into equal “buddies” until the needed order is reached. When a block is freed, its buddy can be merged quickly if that buddy is also free and the pair is aligned at the right boundary.

```text
512K free
├── 256K
│   ├── 128K  ← 100K request (28K internal waste)
│   └── 128K
└── 256K
```

Its power-of-two structure makes locating and coalescing buddy pairs efficient. The trade-off is internal fragmentation: a request just above half a block may consume nearly twice its size. Buddy allocation manages free space; it does not mean every process has one 2^n-sized virtual address space.

---

## 5. Segmentation: memory regions with meaning

A process is not just an undifferentiated byte array. It has regions with different purposes and access rules. **Segmentation** exposes this logical structure: a process can have a **code** segment (instructions, usually read/execute), a **heap** (dynamic allocations, typically grows upward), and a **stack** (function calls, local variables, return addresses, often grows downward).

Why does the stack often grow downward? The heap can grow upward from its lower boundary while the stack grows downward from the top of the address space; the free gap between them can serve either as they expand. This is a useful conventional layout, not a law of physics. Hardware tracks a segment's growth direction with a direction bit (for example, positive/upward versus negative/downward). The OS and translation logic use it to interpret bounds and expansion; a negative-growth segment's valid offsets are checked relative to its upper end rather than assuming every segment grows upward.

```text
Higher addresses
┌──────────────────────┐
│ Stack     grows down ↓│
│          free gap     │
│ Heap      grows up   ↑│
│ Data                 │
│ Code (instructions)  │
└──────────────────────┘
Lower addresses
```

### 5.1 Segment table and protection

A logical segmented address is a pair `<segment number, offset>`. For each process, a **segment table** stores metadata such as:

| Segment | Base (physical start) | Limit (size) | Protection |
|---|---:|---:|---|
| Code | 4000 | 1200 | Read, Execute |
| Heap | 9000 | 600 | Read, Write |
| Stack | 15000 | 800 | Read, Write |

`Base` locates the segment in physical memory; `Limit` gives its valid extent. Protection bits (`R/W/X`) specify which operations are allowed. A write to read-only code, for instance, is rejected even if its address is in range.

### 5.2 Worked translation: `<segment, offset>`

Translate `<1, 120>` using the table above (segments numbered 0, 1, 2):

1. Segment number `1` selects the Heap entry.
2. Its limit is `600`; check `offset < limit`: `120 < 600`, so it is valid.
3. Physical address is `base + offset = 9000 + 120 = 9120`.
4. Check the requested operation against permissions; a read or write is allowed here.

Now translate `<2, 800>`:

1. Segment `2` selects Stack, limit `800`.
2. Check `800 < 800`: false. The offset is at the exclusive boundary, so it is out of bounds.
3. Hardware raises a protection exception; the OS may report a segmentation fault and terminate the process.

```text
logical <segment, offset>
          │
          ├── segment number valid?
          ├── offset within limit?
          ├── requested R/W/X permitted?
          └── physical = base + offset
```

> ⚠️ **Trap:** A segmentation fault is not necessarily a “segmentation system” problem. It commonly means a program made an invalid memory access; modern systems can raise it under paged memory too. In the translation example, `offset == limit` is invalid.

### 5.3 Why it helps—and what it does not solve

Segmentation maps logical regions separately. Heap and stack can grow toward each other into available address space, instead of requiring a single fixed allocation sized for their maximum combined growth. It also supports region-specific protection and sharing, such as read/execute code.

But each segment is variable-sized and generally needs a contiguous physical range. When segments are allocated and freed, holes of different sizes remain. Thus segmentation can still suffer **external fragmentation** and may need coalescing or costly compaction. It changes the logical view and enables per-region policy; it does not make physical free space magically contiguous.

| Approach | Main allocation unit | Main fragmentation concern | Key idea |
|---|---|---|---|
| Fixed partitions | Predefined partition | Internal | One process per partition |
| Dynamic contiguous | Variable-sized process block | External | Fit a process into one hole |
| Segmentation | Variable-sized logical region | External | Code/heap/stack are distinct regions |
| Paging (next chapter) | Fixed-size page/frame | Internal waste in final page; avoids external contiguous-hole requirement | Map virtual pages to physical frames |

Segmentation sets up the motivation for paging: retain a convenient logical address space while allowing physical memory to be allocated in fixed-size frames rather than requiring every logical region to occupy one contiguous run.

---

## Interview Q&A

**Q1. Why is memory hierarchical?**  
No storage technology is simultaneously fastest, largest, and cheapest. Small fast registers/caches hold the immediate working set; RAM holds active programs; non-volatile storage keeps larger persistent data.

**Q2. Logical versus physical address?**  
A logical/virtual address is produced in a process's address space. A physical address names a real RAM location after hardware translation.

**Q3. Compare compile-time, load-time, and execution-time binding.**  
Compile-time fixes known addresses in the executable; load-time relocation chooses addresses when loading; execution-time binding translates every access, allowing relocation while running and runtime protection.

**Q4. What does base-and-bounds do?**  
The MMU checks logical address `a < bounds`, then maps it to `base + a`. An invalid address triggers an exception, protecting other regions.

**Q5. How does this provide isolation?**  
The OS installs per-process base/bounds values in privileged registers. A process can address only its own logical range; the MMU rejects addresses outside it.

**Q6. Whole-process swapping versus page swapping?**  
Classic swapping moves an entire process between RAM and disk swap space. Modern virtual memory often moves individual pages, so a process can be partly resident.

**Q7. Internal versus external fragmentation?**  
Internal waste is unused space inside an allocated block, typical of fixed partitions. External fragmentation is free space split among holes between allocations, common in dynamic contiguous allocation.

**Q8. Why can a request fail when total free memory is sufficient?**  
With contiguous allocation, one hole must be large enough. Several small holes cannot directly satisfy one large request.

**Q9. What is the difference between First Fit and Next Fit?**  
First Fit restarts searching from the beginning each time; Next Fit resumes from the point of the previous placement and wraps around.

**Q10. How do splitting and coalescing work?**  
Splitting leaves a free remainder after carving a request out of a larger hole. Coalescing merges adjacent free holes after their intervening allocation is freed.

**Q11. Why is compaction expensive?**  
It must move live allocations to gather holes, update or preserve address mappings, and may pause work; the amount of data moved can be large.

**Q12. What is the buddy allocator's trade-off?**  
Power-of-two blocks make splitting and merging aligned buddy pairs fast. Rounding requests up can waste substantial space internally.

**Q13. How does segment translation work?**  
Use the segment number to find base and limit, check `offset < limit` and access permissions, then compute `base + offset`.

**Q14. Why can segmentation still fragment memory?**  
Segments have variable sizes and require contiguous physical ranges. Freed regions may leave separated holes that cannot fit a later segment.

## Self-check (cover and recall)

- [ ] I can order registers, L1/L2/L3, RAM, and secondary storage by speed, capacity, cost per byte, and volatility.
- [ ] I can explain logical/virtual versus physical addresses with an example.
- [ ] I can compare compile-time, load-time, and execution-time address binding.
- [ ] I can calculate `base + logical address` after checking bounds, and explain how privileged MMU registers isolate processes.
- [ ] I can distinguish whole-process swapping from page-level movement.
- [ ] I can explain equal and unequal fixed partitions, internal waste, process size limits, and multiprogramming limits.
- [ ] I can define external fragmentation and explain why total free space may not satisfy a contiguous request.
- [ ] I can work the `[100, 500, 200, 300, 600]` example for First Fit, Next Fit, Best Fit, and Worst Fit, including the 426K outcome.
- [ ] I can define splitting, coalescing, compaction, and state which one moves live allocations.
- [ ] I can explain buddy splitting/merging and the power-of-two internal-fragmentation cost.
- [ ] I can draw code, heap, stack, their typical growth directions, and explain the segment direction bit.
- [ ] I can translate a valid `<segment, offset>` and reject an offset equal to the segment limit.
- [ ] I can explain why segmentation helps with logical regions but still has external fragmentation, motivating paging.
