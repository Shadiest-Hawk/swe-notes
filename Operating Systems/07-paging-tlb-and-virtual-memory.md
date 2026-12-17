# 07. Paging, TLB & Virtual Memory

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP chapters [18: Paging](./Resources/ostep/vm-paging.pdf), [19: TLBs](./Resources/ostep/vm-tlbs.pdf), [20: Smaller Page Tables](./Resources/ostep/vm-smalltables.pdf), [21: Beyond Physical Memory](./Resources/ostep/vm-beyondphys.pdf), and [22: Replacement Policies](./Resources/ostep/vm-beyondphys-policy.pdf).

> **Interview TL;DR:** Paging splits a process's virtual address space into fixed-size **pages** and RAM into equally sized **frames**; a page table maps virtual page numbers (VPNs) to physical frame numbers (PFNs), while the offset within a page is copied unchanged. This avoids external fragmentation, but a naive per-process page table can be huge and every uncached translation costs extra memory work. A **TLB** caches recent VPN→PFN mappings, exploiting temporal and spatial locality; ASIDs/PCIDs let translations from several processes coexist safely. Multi-level, hashed and inverted tables trade lookup work against page-table space. Virtual memory makes address spaces private and lets programs use more memory than RAM by keeping inactive pages on storage; on a page fault, the OS validates the access, finds or frees a frame, reads the page, updates metadata and restarts the instruction. When RAM is full, FIFO, OPT, LRU, Clock and frequency policies choose victims. If a process's active working set does not fit, it repeatedly faults and the machine thrashes; working-set and page-fault-frequency controls help keep demand within available frames.

---

## 1. The memory problem: a process needs addresses, RAM has locations

A program is written as if it owns a clean, private range of addresses: its instructions refer to code, stack, heap and data at addresses such as `0x00401234`. But the machine has a finite pool of physical RAM shared among the kernel and many processes. If every program had to use the raw physical addresses directly, the OS would need to place each process in one contiguous RAM region, relocate all its addresses whenever it moved, and prevent one process from accidentally reading another's memory.

**Virtual memory** gives each process its own virtual address space. The CPU issues a virtual address; hardware and the OS translate it to a physical address, check permissions, and arrange for a page to be loaded when needed. Think of a virtual address as a page number plus a position inside that page, and the page table as the process-specific directory telling the system where that page currently resides.

```text
Process A virtual space        Process B virtual space
┌──────────────┐               ┌──────────────┐
│ VPN 0        │──┐            │ VPN 0        │──┐
│ VPN 1        │  │ page table │ VPN 1        │  │ page table
│ VPN 2        │  └──────┐     │ VPN 2        │  └──────┐
└──────────────┘         ▼     └──────────────┘         ▼
                    ┌────────────────────────────┐
Physical RAM        │ frame 0 │ frame 1 │ ...   │
                    └────────────────────────────┘
```

The two processes can both use virtual address `0x1000` yet map it to different frames. That is the basic source of isolation; permissions add the rule about which kind of access is allowed.

## 2. Paging: fixed-size pieces and address translation

### 2.1 Pages, frames and why fixed size helps

**Paging** divides virtual memory into equal-sized blocks called **pages** and physical memory into same-sized blocks called **frames**. A page can be placed in any available frame; pages belonging to one process do not need to be adjacent in RAM. The OS tracks which virtual page is in which physical frame.

| Term | Belongs to | Meaning | Analogy |
|---|---|---|---|
| **Page** | Virtual address space | Fixed-size block of a process's address space | A numbered book page |
| **Frame** | Physical RAM | Same-size slot that can hold one page | A numbered shelf slot |
| **VPN** | Virtual address | Page number within the process | Book page number |
| **PFN** | Physical address | Frame number in RAM | Shelf slot number |
| **Offset** | Both addresses | Byte position inside a page/frame | Position on that page |

Because any page fits any frame, the OS need not find a single large contiguous free region for a process. This eliminates **external fragmentation**: free RAM can be scattered among frames and still be useful. Fixed-size allocation can leave **internal fragmentation**: if the process's final allocated page is only partly used, the unused tail of that page cannot be assigned to another process. With a 4 KiB page, that tail is less than 4 KiB. (Other sources of internal waste may exist, but this is the basic paging example.)

> ⚠️ **Trap:** Pages are virtual; frames are physical. Their sizes match, but the words do not mean the same thing. Also, paging removes external fragmentation; it does not promise zero wasted bytes.

### 2.2 Split an address into VPN and offset

With a page size of `2^n` bytes, exactly `n` low-order address bits select the byte offset. All higher virtual-address bits form the VPN. The offset is preserved during translation because the page and its destination frame have identical size.

**Worked example: 32-bit virtual addresses, 4 KiB pages**

1. `4 KiB = 4096 bytes = 2^12`, so the offset needs **12 bits**.
2. A virtual address has 32 bits, so the VPN has `32 − 12 = 20` bits.
3. There are `2^20` possible virtual pages.

```text
32-bit virtual address
┌──────────────────────┬────────────┐
│ VPN: 20 bits         │ offset: 12 │
└──────────────────────┴────────────┘
     page-table lookup       copied
              │                │
              ▼                ▼
┌──────────────────────┬────────────┐
│ PFN: physical frame  │ offset: 12 │ = physical address
└──────────────────────┴────────────┘
```

Suppose a toy system has 8-bit virtual addresses and 16-byte pages. Since `16 = 2^4`, the low 4 bits are the offset and the high 4 bits the VPN. Let virtual address `0xAB` (`1010 1011₂`) map from VPN `0xA` to PFN `0x3`:

```text
VA 0xAB = 1010 | 1011       VPN 0xA | offset 0xB
PTE says VPN 0xA → PFN 0x3
PA       = 0011 | 1011       PFN 0x3 | same offset 0xB
         = 0x3B
```

The page table changes the upper bits only. The byte at offset `0xB` in virtual page A becomes the byte at offset `0xB` in physical frame 3.

### 2.3 Page tables and page-table entries

A **page table** is the mapping data structure for one address space. In the simplest design it is an array indexed by VPN; its entry at index `v` describes virtual page `v`. The OS stores a page-table base pointer for the running process (traditionally described by a page-table base register, PTBR); a context switch changes which address space's table is active.

A **page-table entry (PTE)** typically includes a PFN plus status and permission bits. Exact bit names and combinations differ by architecture, but the ideas are broadly portable:

| PTE field | What it tells the MMU/OS |
|---|---|
| **PFN** | Physical frame containing the page, when resident |
| **Valid / Present** | Whether the mapping is legal and/or currently resident (architectures may distinguish these concepts) |
| **Read / Write / Execute** | Which operations are permitted; an instruction fetch, load and store are checked differently |
| **User / Kernel** | Whether user mode may access the page, or only privileged kernel mode |
| **Reference / Accessed** | Whether the page has been accessed recently; replacement policy can inspect or clear it |
| **Dirty / Modified** | Whether a store changed the page since it was read from backing storage; dirty data needs writing back before reuse |

The valid/present distinction deserves care. A virtual page may be a legal part of a process but currently reside on disk, or it may be an illegal address that the process must not access. Real systems encode these states in architecture-specific ways; the OS's metadata disambiguates them. Protection violations (for example, writing a read-only page) are different from a valid-but-nonresident page fault.

### 2.4 Why the simple table is surprisingly large

For a 32-bit virtual address and 4 KiB pages there are `2^20` VPNs. If every PTE is 4 bytes, the simple linear page table requires:

```text
2^20 entries × 4 bytes/entry
= 1,048,576 × 4
= 4,194,304 bytes
= 4 MiB per process
```

That is before storing application data, and a hundred such processes would imply roughly 400 MiB for these tables if each full table were allocated. Most processes do not use every possible virtual page, so storing one flat PTE for every possibility wastes space. Section 4 covers structures that avoid this cost.

> ⚠️ **Trap:** The 4 MiB is the size of the *hypothetical full linear page table* under the stated 32-bit/4 KiB/4-byte-PTE assumptions. It is not 4 MiB of page-table memory actually committed by every modern process.

## 3. Translation Lookaside Buffer (TLB)

### 3.1 Why translation needs a cache

If each instruction fetch or load/store first reads the page table from RAM and then reads or writes the requested data, a single memory reference needs at least two RAM accesses: one to fetch the PTE, another for the data. The page-table walk itself uses memory, so translation can become a substantial cost. A **Translation Lookaside Buffer (TLB)** is a small, fast hardware cache of recent translations, usually storing VPN→PFN and relevant permissions.

```text
Virtual address (VPN | offset)
            │
            ▼
        ┌───────┐
        │  TLB  │── hit ──► PFN + offset ──► data/instruction access
        └───┬───┘
            └── miss ──► page-table walk ──► fill TLB ──► retry/access
```

### 3.2 Hit and miss paths

**TLB hit:** hardware finds the VPN (and matching address-space tag), checks access rights, combines the cached PFN with the unchanged offset, and performs the physical access. The page table is not read for this translation.

**TLB miss:** the translation is absent from the cache. A **hardware-managed TLB** has the MMU walk the page table, check validity and permissions, then install a translation. A **software-managed TLB** traps to the OS, which locates the PTE and loads the TLB using privileged instructions. Either path continues the faulting memory operation if the mapping is valid. A TLB miss is not itself necessarily a page fault: the page may be in RAM but its translation simply was not cached.

| Event | What is missing? | Typical consequence |
|---|---|---|
| **TLB miss** | Cached translation | Walk/look up page table; often no disk I/O |
| **Page fault** | Required page is not resident, or access is invalid/protected | OS trap; may require disk I/O or terminate the process |

### 3.3 Effective access time (EAT)

Use a deliberately simple model: TLB lookup time `t = 1 ns`, RAM access time `m = 100 ns`, and TLB hit rate `h = 0.98`. Count one RAM access for the data on a hit and two RAM accesses on a miss (one for the page table, one for data). Then:

```text
EAT = h × (t + m) + (1 − h) × (t + 2m)
    = 0.98 × 101 ns + 0.02 × 201 ns
    = 98.98 ns + 4.02 ns
    = 103 ns
```

Without the TLB, the simplified cost is `2m = 200 ns`. A 98% hit rate nearly halves the translation overhead in this model. Some textbook formulas omit TLB lookup cost or assume parallel lookup; state your assumptions before calculating. Page faults are excluded here because their disk latency is many orders of magnitude larger and should be analyzed separately.

> ⚠️ **Trap:** A 98% hit rate does not mean “98% of accesses take 1 ns.” A hit still has to access RAM for the requested data. Also, EAT depends on the exact hardware timing assumptions.

### 3.4 Locality makes a small TLB effective

Programs tend to reuse the same small set of addresses over short intervals:

- **Temporal locality:** if code or data was used recently, it is likely to be used again soon. A loop repeatedly touching one page benefits from its translation staying in the TLB.
- **Spatial locality:** if one address is used, nearby addresses are likely to be used soon. Consecutive array elements often lie on the same page, so one translation covers many element accesses.

The TLB caches translations for pages, not individual bytes. A sequential traversal can therefore incur a miss when it first enters a page, then hits for many nearby accesses.

### 3.5 Context switches, flushes and ASIDs/PCIDs

On a context switch, the same VPN can mean different things in two processes. If stale translations remain usable, one process could access another process's frame. A simple solution is to **flush** relevant TLB entries whenever the address space changes. That is safe but discards useful cached translations, causing misses after every switch.

Another solution tags each TLB entry with an **Address Space Identifier (ASID)**. On x86, a related feature is the **Process-Context Identifier (PCID)**. Lookup compares both VPN and the current address-space tag, so translations from several processes can coexist without confusing equal VPNs. Tags are finite and can be reused; the OS must invalidate entries appropriately when an identifier is recycled or mappings change.

> ⚠️ **Trap:** ASID/PCID does not make a translation globally valid. It prevents address-space confusion by tagging entries; permission checks and invalidation still matter.

## 4. Page tables that do not waste so much space

Large virtual spaces make flat tables expensive, especially when a process uses a few sparse regions (code, heap and stack separated by vast unmapped gaps). Alternative organizations trade some lookup complexity for smaller resident metadata.

### 4.1 Multi-level / hierarchical page tables

Split the VPN into fields. The first field indexes a **page directory** (or upper-level table); its entry points to a lower-level page table. The next field indexes that table to find the PTE. For example, in a toy 32-bit system, one might split a 20-bit VPN into 10-bit directory index and 10-bit table index:

```text
32-bit VA:  [ directory index: 10 ][ table index: 10 ][ offset: 12 ]
                      │                    │
                      ▼                    ▼
                 page directory ───────► page table ──► PTE / PFN
```

If an entire region of virtual space is unmapped, its lower-level table need not exist. Only directories and leaf tables needed for mapped regions consume memory. This is the key saving: the top level describes where lower-level structures exist, rather than reserving every possible leaf entry up front.

On a TLB miss, however, the hardware must walk the hierarchy. A two-level table typically needs two memory reads for the directory and PTE, then another for the actual data (ignoring caches); deeper trees add more walk steps. A TLB hit remains the common fast path. x86-64 uses a hierarchical page-table walk with multiple levels (commonly described as four or five levels depending on mode and implementation); the high-level idea is repeated radix-tree indexing, not one enormous flat array.

### 4.2 Hashed page tables

A **hashed page table** hashes a virtual page identifier (often including the process/address-space identifier) to a bucket. A bucket may contain a chain of entries holding VPN, PFN and a link to the next collision. Lookup hashes the key and checks candidates until it finds the matching VPN and address space.

Hashing can be attractive for very large, sparse address spaces because it stores mappings that exist rather than an entry for every possible VPN. Average lookup can be close to constant time with a good hash table and controlled load factor, but collisions and chain length make it not a guaranteed `O(1)` worst case. Hash tables also need resizing/space management and careful address-space tagging.

### 4.3 Inverted page tables

With a conventional table, each process has an entry per *virtual* page. An **inverted page table** instead has roughly one entry per *physical frame* for the whole system. Each entry says which process/address space and virtual page currently occupies that frame.

| Organization | Entries primarily track | Main advantage | Main cost |
|---|---|---|---|
| Per-process linear | Every possible virtual page | Direct VPN indexing | Huge for sparse address spaces |
| Multi-level | Allocated portions of virtual page tables | Skips empty regions | More reads on a TLB miss |
| Hashed | Existing virtual-page mappings | Scales with mappings; sparse-friendly | Hash collisions and lookup work |
| Inverted | Physical frames in the machine | Space roughly tracks RAM frames | Finding a VPN may require hashing/searching; sharing is more involved |

For an inverted table, a lookup needs the pair `(address-space ID, VPN)` and finds the frame whose entry matches. The table is small compared with one full virtual table per process when virtual spaces are huge, but lookup is less direct; systems often use a hash structure to locate entries quickly. Thus, “one table for RAM” saves space, while the lookup structure and process identity keep translation practical.

### 4.4 Hybrid paging and segmentation

Segmentation divides a process according to meaningful variable-sized regions such as code, heap and stack; paging divides each region into fixed-size pages. A hybrid can give each segment its own page table, so large holes between segments need not be represented in one flat table. The segment identifies a region and its table; the page number indexes within it.

This can combine the programmer-visible organization of segments with paging's easy frame allocation. It also adds complexity: segment bounds/protection plus page-table translation must be checked, and variable-sized segment organization can still have its own allocation issues. Modern systems generally rely primarily on paging, with architecture-specific segmentation remnants or uses.

## 5. Virtual memory and demand paging

### 5.1 Why virtual memory exists

Virtual memory is more than a way to pretend RAM is larger. It gives each process a protected address space, simplifies loading (the OS maps program regions without demanding one contiguous physical block), enables controlled sharing (for example, shared libraries or shared memory), and allows inactive parts of a program to live in backing storage rather than RAM. It lets a program's virtual size exceed available physical RAM, although the actively used pages still must fit well enough for acceptable performance.

### 5.2 Demand paging

**Demand paging** means the OS brings a page into RAM only when an access actually needs it. At process start, some systems can leave most pages nonresident. The first access to a missing but legal page triggers a page fault; after the OS loads it and retries the operation, execution proceeds. This saves I/O for pages never used and makes startup quicker, but the first access pays the fault cost.

### 5.3 Page-fault control flow, one step at a time

Suppose a load instruction references a legal virtual page whose contents are currently on storage:

1. **Hardware detects the condition** during translation and traps to the kernel, recording enough state to resume.
2. **The OS validates the virtual address and operation.** If the address is outside the process's legal mappings, or violates permissions, the OS reports an error (typically a segmentation fault signal/exception). A not-present mapping alone does not prove the access is illegal.
3. **Locate the page's backing contents**, such as an executable file or swap area.
4. **Obtain a frame.** Use a free frame if one exists. If RAM is full, choose a victim with a replacement policy. If the victim is dirty, schedule a write-back before reusing its frame; a clean page can usually be discarded because its unchanged contents remain in backing storage.
5. **Read the requested page** into the frame. The process may block while storage I/O runs, allowing the OS to schedule another runnable process.
6. **Update metadata:** mark the page present, record its PFN and permissions, clear/update status bits as appropriate, and invalidate stale TLB state if necessary.
7. **Resume and restart the faulting instruction.** It is retried as if the page had been resident all along; the access now succeeds, assuming no other error.

```text
load/store → translation sees nonresident page → trap to OS
     │                                           │
     └───────────────────────────────────────────┘
                         ▼
         legal mapping/access? ── no ──► protection error
                  │ yes
                  ▼
       free frame? ─ no ─► choose victim; write if dirty
                  │
                  ▼
             read page from storage
                  ▼
          update PTE/TLB metadata
                  ▼
       restart the same instruction
```

The fault is expensive because storage access is far slower than RAM. Therefore a low page-fault rate matters greatly to performance.

> ⚠️ **Trap:** A page fault is not automatically a bug. It is a normal mechanism for loading a valid page on demand. An invalid address or forbidden operation is the error case.

### 5.4 Pure demand paging and copy-on-write

In **pure demand paging**, a process may begin with no user pages resident. The first instruction fetch faults in the code page; later references bring in additional pages as needed. Real systems commonly combine demand paging with limited prefetching or other optimizations, but the defining principle is that access triggers loading.

**Copy-on-write (COW)** makes `fork()` efficient. Parent and child initially map the same physical pages, typically read-only and marked for COW. Neither process copies all memory immediately. If either attempts to write a shared page, the protection fault tells the OS to allocate a private frame, copy the old contents, update that process's PTE to writable, and retry the store. Unmodified pages remain shared. COW is a case where a protection fault is an intentional signal to perform a copy, rather than an invalid access.

## 6. Page replacement: deciding what leaves RAM

If no free frame exists when a page must be brought in, the OS must choose a resident **victim**. A replacement algorithm tries to minimize future page faults; it does not know the future exactly, so practical algorithms use past access information as clues. All traces below count the initial loading of each referenced page as a fault.

### 6.1 FIFO and Belady's anomaly

**First-In, First-Out (FIFO)** evicts the page that has been resident the longest. Maintain pages in arrival order; a hit does not change the order. FIFO is simple, but an old page may still be heavily used.

Classic reference string: `1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5`.

**FIFO with 3 frames** (leftmost is oldest):

| Ref | Frames after reference (oldest → newest) | Result |
|---:|---|---|
| 1 | `[1, –, –]` | Fault |
| 2 | `[1, 2, –]` | Fault |
| 3 | `[1, 2, 3]` | Fault |
| 4 | `[2, 3, 4]` | Fault; evict 1 |
| 1 | `[3, 4, 1]` | Fault; evict 2 |
| 2 | `[4, 1, 2]` | Fault; evict 3 |
| 5 | `[1, 2, 5]` | Fault; evict 4 |
| 1 | `[1, 2, 5]` | Hit |
| 2 | `[1, 2, 5]` | Hit |
| 3 | `[2, 5, 3]` | Fault; evict 1 |
| 4 | `[5, 3, 4]` | Fault; evict 2 |
| 5 | `[5, 3, 4]` | Hit |

Total: **9 faults**.

**FIFO with 4 frames:**

| Ref | Frames after reference (oldest → newest) | Result |
|---:|---|---|
| 1 | `[1, –, –, –]` | Fault |
| 2 | `[1, 2, –, –]` | Fault |
| 3 | `[1, 2, 3, –]` | Fault |
| 4 | `[1, 2, 3, 4]` | Fault |
| 1 | `[1, 2, 3, 4]` | Hit |
| 2 | `[1, 2, 3, 4]` | Hit |
| 5 | `[2, 3, 4, 5]` | Fault; evict 1 |
| 1 | `[3, 4, 5, 1]` | Fault; evict 2 |
| 2 | `[4, 5, 1, 2]` | Fault; evict 3 |
| 3 | `[5, 1, 2, 3]` | Fault; evict 4 |
| 4 | `[1, 2, 3, 4]` | Fault; evict 5 |
| 5 | `[2, 3, 4, 5]` | Fault; evict 1 |

Total: **10 faults**. Here adding a frame increased faults from 9 to 10: **Belady's anomaly**. FIFO's resident sets do not preserve a useful inclusion relationship as capacity grows, so more space can paradoxically produce a worse trace.

> ⚠️ **Trap:** On a FIFO hit, do not move the page to the back. That would be recency tracking (closer to LRU), not FIFO. And the classic example's 3-frame and 4-frame counts are 9 and 10 respectively.

### 6.2 Optimal (OPT / MIN)

**Optimal replacement** evicts the resident page whose next use is farthest in the future (or which is never used again). It is a theoretical benchmark: no online OS can know an arbitrary future reference string exactly, but OPT tells us the minimum possible number of faults for that trace and frame count.

For the same string with 3 frames:

| Ref | Frames after reference | Result / decision |
|---:|---|---|
| 1 | `[1, –, –]` | Fault |
| 2 | `[1, 2, –]` | Fault |
| 3 | `[1, 2, 3]` | Fault |
| 4 | `[1, 2, 4]` | Fault; evict 3 (farthest next use, after 1 and 2) |
| 1 | `[1, 2, 4]` | Hit |
| 2 | `[1, 2, 4]` | Hit |
| 5 | `[1, 2, 5]` | Fault; evict 4 (farthest next use, after 1 and 2) |
| 1 | `[1, 2, 5]` | Hit |
| 2 | `[1, 2, 5]` | Hit |
| 3 | `[3, 2, 5]` | Fault; evict 1 (never used again) |
| 4 | `[4, 2, 5]` | Fault; evict 3 (never used again) |
| 5 | `[4, 5, 2]` | Hit |

Total: **7 faults**. At reference 4, page 3 has the farthest next use (after 1 and 2); at reference 5, page 4 has the farthest next use (after 1 and 2). At reference 3, page 1 is no longer needed, and at reference 4, page 3 is no longer needed. OPT has the **stack property**: the pages resident with `n` frames form a subset of those resident with `n+1` frames at each point (under the same trace), so increasing frames cannot increase its faults. It therefore does not exhibit Belady's anomaly.

### 6.3 LRU (Least Recently Used)

**LRU** evicts the page whose most recent reference was farthest in the past. It uses recency as a practical guess that pages used recently are more likely to be used again soon (temporal locality).

Trace the same sequence with 3 frames; list most-recently-used first:

| Ref | Frames after reference (MRU → LRU) | Result / decision |
|---:|---|---|
| 1 | `[1, –, –]` | Fault |
| 2 | `[2, 1, –]` | Fault |
| 3 | `[3, 2, 1]` | Fault |
| 4 | `[4, 3, 2]` | Fault; evict 1 |
| 1 | `[1, 4, 3]` | Fault; evict 2 |
| 2 | `[2, 1, 4]` | Fault; evict 3 |
| 5 | `[5, 2, 1]` | Fault; evict 4 |
| 1 | `[1, 5, 2]` | Hit |
| 2 | `[2, 1, 5]` | Hit |
| 3 | `[3, 2, 1]` | Fault; evict 5 |
| 4 | `[4, 3, 2]` | Fault; evict 1 |
| 5 | `[5, 4, 3]` | Fault; evict 2 |

Total: **10 faults**. LRU is a **stack algorithm**: its contents with `n` frames are included in its contents with `n+1`, so it cannot suffer Belady's anomaly. Exact LRU can be implemented by updating a timestamp/counter per access or maintaining an ordered stack/list. Both require work on hits (and a list may require moving an entry), so hardware/OS implementations often use approximations such as Clock rather than exact LRU.

> ⚠️ **Trap:** OPT uses the future and is not a directly implementable general-purpose policy. LRU uses the past and is implementable in principle, but maintaining exact recency on every access can be too costly.

### 6.4 Clock / Second-Chance and enhanced Clock

**Clock** arranges frames in a circle and keeps a hand. Each page has a reference bit `R`, set when accessed. When a victim is needed:

1. Inspect the hand's page.
2. If `R = 0`, evict it.
3. If `R = 1`, clear it to 0, give it a second chance, advance the hand, and continue.

This approximates LRU: pages touched since the hand last passed receive protection, while untouched pages become candidates. It avoids exact ordering updates on every access.

The **dirty bit** `D` matters because a modified page must be written back before its frame can be reused; a clean page can be discarded and later re-read from its backing file. **Enhanced Second-Chance** considers `(R,D)` classes, preferring a page that is both unreferenced and clean, then relaxing one condition at a time:

| Class `(R,D)` | Meaning | Relative desirability as victim |
|---|---|---|
| `(0,0)` | Not recently referenced, clean | Best: no write-back and no recent use |
| `(0,1)` | Not recently referenced, dirty | Old, but costs write-back |
| `(1,0)` | Recently referenced, clean | Recently used; cheap if evicted |
| `(1,1)` | Recently referenced, dirty | Recently used and costly to write |

An implementation may scan classes in this order, clearing reference bits while scanning; exact mechanics vary. The central idea is to balance recency against the I/O cost of a dirty victim.

> ⚠️ **Trap:** A dirty page is not “invalid.” It is a resident page changed in memory. Its dirty bit says the backing copy is stale and must be updated before discarding the in-memory version.

### 6.5 LFU and MFU

**Least Frequently Used (LFU)** evicts the page with the smallest reference count, on the theory that rarely used pages are less valuable. **Most Frequently Used (MFU)** evicts the page with the largest count; one intuition is that a low-count page may have just arrived and not yet had time to accumulate references.

Both can make poor decisions because a count over the entire past may not describe the current phase of a program. LFU can keep an old once-popular page long after the workload has moved on. Counters need aging/decay or phase awareness to remain useful. MFU can punish a currently popular page and its “new pages should stay” intuition is not universally right. Neither pure policy is as common as practical approximations based on recency and hardware reference information.

### 6.6 At-a-glance comparison

| Policy | Victim rule | Knows future? | Belady anomaly? | Main strength / weakness |
|---|---|---:|---:|---|
| FIFO | Oldest arrival | No | **Yes** | Very simple; ignores how often/recently used |
| OPT | Farthest next use | Yes | No | Best possible benchmark; not generally implementable |
| LRU | Least recently used | No | No | Strong locality model; exact tracking costs work |
| Clock | First `R=0` at hand | No | Not a stack guarantee | Cheap LRU approximation; quality depends on workload |
| Enhanced Clock | Prefer low `R`, low `D` | No | No general stack guarantee | Accounts for recency and write-back cost |
| LFU | Smallest historical count | No | Not generally a stack guarantee | Captures frequency; stale counts can mislead |
| MFU | Largest historical count | No | Not generally a stack guarantee | Sometimes protects very new pages; often weak in practice |

## 7. Thrashing and frame allocation

### 7.1 What thrashing looks like

A process has a **locality**: during one phase it repeatedly uses a limited collection of pages. If it receives fewer frames than that active set needs, it faults, evicts a page it will soon need, faults again, and spends its time moving pages rather than doing useful CPU work. **Thrashing** is this state of excessive paging where the system spends more time servicing page faults and storage I/O than executing processes.

As the OS admits more processes (multiprogramming rises), CPU utilization can initially improve because there is more runnable work while another process waits for I/O. Past a point, the combined working sets exceed RAM. Faulting and disk queues surge, leaving less useful CPU work:

```text
CPU
utilization       .-''''''-.
     high        /          \
                /            \
               /              `--.
              /                   `----  thrashing: most time paging
     low  ___/ 
          +------------------------------------►
                    degree of multiprogramming
```

The curve is conceptual, not a universal measured shape. The falling region is the warning: adding more processes can lower total throughput.

### 7.2 Global/local replacement and how many frames each process gets

With **global replacement**, a faulting process may evict a frame belonging to any process. This gives the OS flexibility to move frames toward processes currently using them, but one process's behavior can harm another's fault rate. With **local replacement**, a process chooses victims only from its own assigned frames; performance is more isolated, but idle frames owned by another process may be unavailable to it.

| Allocation policy | Rule | Simple example with 100 usable frames and 4 processes |
|---|---|---|
| **Equal** | Give each process the same number | 25 frames each, regardless of size |
| **Proportional** | Allocate in proportion to process size (or another chosen weight) | A process twice as large as another receives roughly twice as many frames |

Allocation is constrained by minimum needs and the changing working sets. Equal allocation is easy to reason about, while proportional allocation acknowledges different process sizes. Neither alone guarantees that all active pages fit.

### 7.3 Working-set model (Denning)

The **working set** estimates the pages a process has referenced in a recent time window. Write `W(t, Δ)` for the set of distinct pages referenced during the interval `(t − Δ, t]`, where `t` is the current time and `Δ` is the window size. Its size `|W(t, Δ)|` approximates the process's current locality.

If the OS gives a process enough frames to hold its working set, it should fault relatively little while that locality remains stable. When the process changes phase, a new set of pages becomes active and some transition faults are expected. If the sum of working-set demands across runnable processes exceeds available frames, the OS can reduce the degree of multiprogramming (suspend/swap out a process) rather than let everyone thrash.

The model depends on choosing/approximating `Δ`: too small misses part of a locality; too large includes pages from old phases. Real systems estimate reference behavior rather than keeping an exact history of every access.

### 7.4 Page-Fault Frequency (PFF)

**PFF** controls allocation using the observed page-fault rate of each process. Set an acceptable **upper** and **lower** bound:

- If a process's fault rate rises above the upper bound, allocate it another frame if possible.
- If its fault rate falls below the lower bound, it may be holding more frames than useful; reclaim one.
- If no frame can satisfy a high-fault process, the OS may need to suspend another process or reduce system load.

This is feedback control: faults are a signal that the current allocation may be too small, while a very low rate can indicate excess allocation. PFF is simpler than modeling the exact working set but can react late or oscillate if thresholds and adjustment rates are poorly chosen.

> ⚠️ **Trap:** “More processes means more CPU utilization” is only true before memory pressure becomes dominant. If aggregate working sets do not fit, increasing multiprogramming can cause thrashing and reduce CPU utilization.

## 8. End-to-end mental model

When the CPU references a virtual address, split it into VPN and offset. The TLB first tries to find a tagged translation. On a hit, permissions are checked and PFN plus the unchanged offset forms the physical address. On a miss, a page-table walk finds the PTE; a resident, permitted page can populate the TLB. A legal page that is not resident traps to the OS, which loads it (possibly after choosing and writing back a victim) and restarts the instruction. If the access is illegal or violates protection, the OS reports an error instead. Replacement policy, frame allocation and locality determine whether this mechanism is a rare pause or a system-wide performance problem.

## Interview Q&A

**Q1. What is the difference between a page and a frame?**  
A page is a fixed-size block in virtual memory; a frame is an equally sized slot in physical RAM. The page table maps a virtual page to whichever frame currently holds it.

**Q2. How does paging avoid external fragmentation?**  
Any page fits any free frame, so a process need not occupy one contiguous physical region. Scattered free frames remain usable. Paging can still waste part of a final page through internal fragmentation.

**Q3. For a 32-bit VA and 4 KiB pages, how many VPN and offset bits are there?**  
4 KiB is `2^12` bytes, so offset = 12 bits and VPN = `32 − 12 = 20` bits. There are `2^20` possible pages.

**Q4. Why is a simple page table 4 MiB in that example?**  
There are `2^20` entries, one per VPN; at 4 bytes each, `2^20 × 4 = 4 MiB` for a full linear table.

**Q5. What does the offset do during translation?**  
It selects a byte within a page and is copied unchanged into the physical address. Translation replaces VPN with PFN.

**Q6. Name important PTE fields.**  
PFN, valid/present state, read/write/execute permissions, user/kernel privilege, reference/accessed bit, and dirty/modified bit. Exact encodings are architecture-specific.

**Q7. What is a TLB and why does it help?**  
It is a small fast cache of recent virtual-to-physical translations. Without it, even a simple translation may require reading a PTE from RAM before accessing the requested data; locality makes cached translations frequently reusable.

**Q8. Is every TLB miss a page fault?**  
No. A TLB miss means the translation is not cached. A page-table walk may find a valid resident page. A page fault occurs when the needed page is nonresident or the access requires OS handling for validity/protection.

**Q9. Calculate EAT for 98% hit rate, 1 ns TLB, 100 ns RAM under the two-access miss model.**  
`0.98(1+100) + 0.02(1+200) = 103 ns`. A hit costs TLB lookup plus one RAM access; a miss costs TLB lookup plus PTE and data RAM accesses.

**Q10. What problem do ASIDs/PCIDs solve?**  
They tag TLB entries with an address-space identity, allowing translations from multiple processes to coexist. Without tags, systems can flush translations on context switches; tag reuse and mapping changes still require invalidation.

**Q11. How do multi-level page tables save memory?**  
They allocate lower-level page-table pieces only for virtual regions that have mappings. Empty address-space regions need no leaf table, at the cost of more memory reads on a TLB miss.

**Q12. Compare hashed and inverted page tables.**  
Hashed tables map a virtual-page/address-space key through hash buckets and can be sparse-friendly, with collision costs. Inverted tables keep roughly one entry per physical frame for the whole system, reducing table size but making virtual-to-frame lookup less direct.

**Q13. What happens on a valid page fault?**  
The OS validates the mapping and access, finds a free frame or evicts one (writing a dirty victim if needed), reads the page, updates the PTE/TLB state, then retries the faulting instruction.

**Q14. What is pure demand paging?**  
Starting with no user pages resident and bringing each page in only when first accessed. Even the first instruction may fault in this model.

**Q15. Why is `fork()` with copy-on-write efficient?**  
Parent and child initially share read-only physical pages. A write causes a protection fault; the OS copies only that page into a private frame and retries. Unchanged pages are never copied.

**Q16. Explain Belady's anomaly and give the classic result.**  
FIFO can have more faults with more frames. For `1,2,3,4,1,2,5,1,2,3,4,5`, FIFO has 9 faults with 3 frames and 10 with 4.

**Q17. Why is OPT a benchmark rather than a normal OS policy?**  
It evicts the page whose next use is farthest in the future, which requires knowing future references. It gives a lower bound on faults for the trace and has the stack property.

**Q18. How does LRU choose a victim, and what is its implementation challenge?**  
It evicts the resident page not used for the longest time. Exact LRU needs recency metadata updated on accesses, which can be costly; Clock approximates it with reference bits.

**Q19. Why consider dirty bits in enhanced Clock?**  
Evicting a dirty page requires writing changed contents back to storage. A clean page can generally be discarded without that write, so `(R,D) = (0,0)` is an attractive victim when available.

**Q20. What is the weakness of LFU?**  
An old page may retain a high historical count after the workload has moved to a new phase, so LFU can keep a page that is no longer useful.

**Q21. Define thrashing.**  
The system spends more time handling page faults and paging I/O than executing useful work, often because active working sets exceed available frames.

**Q22. Compare global and local replacement.**  
Global replacement lets a process take a frame from any process, improving flexibility but coupling performance. Local replacement restricts victims to the process's own allocation, improving isolation but potentially stranding frames.

**Q23. What are `W(t, Δ)` and PFF used for?**  
`W(t, Δ)` is the set of distinct pages referenced during the last `Δ` time units and estimates current locality. PFF adjusts frames based on observed fault rate: above an upper bound add frames; below a lower bound reclaim some.

## Self-check (cover and recall)

- [ ] I can explain virtual addresses, physical addresses, VPNs, PFNs, pages, frames and offsets without mixing the terms.
- [ ] I can split a 32-bit virtual address for a 4 KiB page size and show why the offset survives translation unchanged.
- [ ] I can redo the toy `0xAB → 0x3B` translation and calculate the 4 MiB full linear page-table size.
- [ ] I can name the PTE's mapping, validity, protection, reference and dirty information and say what each is for.
- [ ] I can explain how paging avoids external fragmentation and where internal fragmentation remains.
- [ ] I can draw the TLB hit/miss paths, distinguish a TLB miss from a page fault, and calculate the worked EAT.
- [ ] I can explain temporal/spatial locality and why a context switch raises the flush-versus-ASID/PCID question.
- [ ] I can describe multi-level, hashed and inverted page tables, including each space/time trade-off and how segmentation can be combined with paging.
- [ ] I can walk a valid page fault from trap through validation, frame selection, possible dirty write-back, page-in, PTE update and instruction restart.
- [ ] I can explain pure demand paging and the page-level copy-on-write behavior after `fork()`.
- [ ] I can reproduce FIFO's full 3-frame and 4-frame trace for the classic string and verify 9 vs 10 faults.
- [ ] I can explain why OPT is a benchmark, why LRU costs metadata work, and how Clock uses reference and dirty bits.
- [ ] I can compare LFU and MFU and explain how stale frequency counts mislead.
- [ ] I can define thrashing and sketch the multiprogramming/CPU-utilization curve.
- [ ] I can compare global/local replacement and equal/proportional allocation.
- [ ] I can define `W(t, Δ)` and state how upper/lower PFF bounds adjust frame allocations.
