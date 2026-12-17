# 08. File Systems & Disk Space Management

> Based on Section 9 and Q22/Q29 of [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP Chapters [39: Files and Directories](./Resources/ostep/file-intro.pdf), [40: File System Implementation](./Resources/ostep/file-implementation.pdf), [41: Fast File System](./Resources/ostep/file-ffs.pdf), and [42: Crash Consistency](./Resources/ostep/file-journaling.pdf).

> **Interview TL;DR:** A file system turns persistent blocks into named files and directories. A directory maps a human-readable filename to an inode number; the inode stores metadata and block pointers, but **not the filename**. File descriptors are per-process handles that refer to shared open-file descriptions (which hold offsets), then to in-memory inode objects. On disk, a typical Unix-like layout has a superblock, allocation bitmaps, an inode table and data blocks. Allocation choices trade sequential throughput, random access and growth flexibility. A crash can interrupt a multi-block metadata update; `fsck` repairs by scanning, while journaling records intended updates before applying them. Locality-aware block groups and extents improve practical performance.

---

## 1. Persistent storage and the file abstraction

RAM is fast working space, but its contents normally disappear when power is lost. A disk or SSD is **persistent storage**: data remains available across process termination and reboot. The operating system provides a file system so programs can use names and byte streams instead of managing raw device addresses themselves.

> A **file** is, at its simplest, a named, persistent, linear sequence of bytes. The file system usually does not interpret those bytes: a file named `photo.jpg` might contain anything. The extension is a convention for applications, not proof of the contents.

Think of a storage device as a warehouse of numbered shelves (blocks). A file system keeps a catalogue that says which shelves belong to each file and which human-readable names lead to that file. It must manage both **data** (the bytes) and **metadata** (facts needed to find and protect those bytes).

### 1.1 File attributes

| Attribute | What it tells us | Example |
|---|---|---|
| Name | Human-readable name in a directory | `report.txt` |
| Identifier | Internal identity, commonly an inode number | inode `4102` |
| Type | Kind of object (regular file, directory, link, device, etc.) | regular file |
| Location | Where data blocks or extents are stored | blocks `88, 91, 92` |
| Size | Number of meaningful bytes | `18,420` bytes |
| Protection | Permissions and ownership rules | owner can read/write |
| Timestamps | Creation/change/access-related times (exact set varies) | modified yesterday |
| Link count | Number of directory names referring to an inode | `2` |

Some attributes are directly visible via tools such as `stat`; others are implementation details. For example, a file can have a small logical size while consuming a larger amount of disk space because allocation happens in blocks.

### 1.2 Common file operations

| Operation | Meaning |
|---|---|
| `open(path, flags)` | Resolve a pathname, check permissions, and return a descriptor; flags can request read/write/create/truncate behavior. |
| `read(fd, buffer, n)` | Copy up to `n` bytes from the current offset into memory and advance the offset by the bytes actually read. |
| `write(fd, buffer, n)` | Copy bytes from memory into the file at the current offset and advance it; a short write is possible and must be handled. |
| `lseek(fd, offset, whence)` | Change the current offset relative to start, current position, or end. |
| `fsync(fd)` | Request that file data and required metadata be pushed to stable storage; exact guarantees depend on OS/device and directory updates may need a separate sync. |
| `close(fd)` | Release a descriptor reference. It does not, by itself, promise that recent writes have reached durable media. |
| `unlink(path)` | Remove a directory name (link); storage is reclaimed when no names or active references remain. |
| `truncate(path, size)` | Set file length, discarding bytes beyond the new end or extending the logical length. |
| `append` | Add bytes at the end; append semantics can protect positioning of each write, but not make an arbitrary multi-write transaction atomic. |

An open descriptor behaves like a bookmark in a book: the offset says where the next read or write starts. `lseek` moves the bookmark. Sequential code usually leaves it alone; a database or media player may jump to a particular position.

> ⚠️ **Trap:** `write()` returning successfully often means the kernel accepted data into memory/cache, not necessarily that it is already safe on physical media. Use `fsync()` when the application needs a durability boundary, and understand the filesystem/device contract.

### 1.3 Access methods

| Method | How access works | Example use | Strength / cost |
|---|---|---|---|
| Sequential | Process bytes/records in order | Stream a log file | Simple and efficient for scans; reaching a late record means passing earlier data unless buffered/indexed. |
| Direct (random) | Seek to a byte offset or fixed-size record | Jump to a video frame or database page | Fast positioning when block mapping supports it; caller must know the offset/record location. |
| Indexed | Search an auxiliary index mapping a key to a record/block | Find a student by ID | Fast key lookup; index consumes space and must be maintained when data changes. |

These are access patterns, not mutually exclusive file formats. A regular file can be read sequentially today and accessed randomly tomorrow; an application-level index can sit on top of the same byte-oriented file API.

---

## 2. Directory structures: how names are organised

A **directory** is a special file-system object whose entries map names to object identifiers (often inode numbers). Paths are built by walking these mappings. The directory does not normally contain the file's data bytes.

| Structure | Model | Benefit | Limitation |
|---|---|---|---|
| Single-level | Every file is in one shared directory | Very simple | Names collide; no grouping or per-user organization. |
| Two-level | A master directory points to one directory per user | Users can reuse names independently | Sharing and deeper organization are awkward. |
| Tree-structured | Directories contain files and subdirectories recursively | Natural hierarchy and absolute/relative paths | A strict tree gives each object one parent path. |
| Acyclic graph | Multiple directory entries can reach a shared file/subdirectory, but cycles are forbidden | Sharing without copying data | Deletion and ownership semantics need care; cycles must be prevented. |
| General graph | Links may form cycles | Most flexible naming relationships | Traversal can loop forever; reclamation may need cycle detection/garbage collection. |

Example tree:

```text
                 /
               /   \
            home    etc
             |
           maya
          /    \
      notes   photos
        |
     todo.txt
```

The absolute pathname `/home/maya/notes/todo.txt` is a sequence of lookups: from `/`, find `home`; within that directory, find `maya`; then `notes`; finally `todo.txt`. Each component is interpreted in the directory just reached.

> ⚠️ **Trap:** A directory's name is not stored inside the inode of the file it names. The directory entry contains the name-to-inode mapping. This separation makes renaming a file primarily a directory change rather than a rewrite of the file's inode and contents.

---

## 3. Unix file-system internals: inode, links and open files

### 3.1 What an inode stores

An **inode** (index node) is the file-system record for an object. In a Unix-like design it holds properties such as object type, permissions, owner, size, timestamps, link count and pointers to data blocks. It is identified by an inode number within a file system.

```text
Directory block                         Inode table
+------------------------+              +------------------------------+
| "notes"   -> inode 41  |------------->| inode 41                     |
| "todo.txt"-> inode 93  |              | type: regular file            |
+------------------------+              | size: 12,000 bytes            |
                                         | mode/owner/times/link count   |
                                         | data pointers: ...            |
                                         +---------------+--------------+
                                                         |
                                                         v
                                                data blocks on disk
```

> ⚠️ **The inode filename trap:** The inode does **not** store the filename. A directory entry stores `("todo.txt", 93)` and inode 93 stores the file's metadata and data-block map. One inode can therefore be reached through multiple names (hard links).

### 3.2 Multi-level indexed allocation in an inode

An inode has a small set of direct block pointers for small files, plus pointers to index blocks for larger files. An index block is itself a data-region block containing addresses of file data blocks. This avoids reserving a huge pointer array in every inode.

```text
inode
 +-- direct[0] ------------------------------> data block
 +-- direct[1] ------------------------------> data block
 |       ...
 +-- direct[11] -----------------------------> data block
 +-- single indirect ---> [data ptr, data ptr, ...] ---> data blocks
 +-- double indirect --> [ptr to single-index blocks] -> data blocks
 +-- triple indirect --> [ptr to double-index blocks] -> data blocks
```

#### Worked maximum-size calculation

Assume a classic illustrative layout: 4 KiB blocks, 4-byte block addresses, 12 direct pointers, and one pointer each to single-, double- and triple-indirect blocks. Actual filesystems may use different inode layouts, address widths, extent trees and maximum-size limits; this calculation explains the levels.

1. **Pointers per index block** = `4 KiB / 4 bytes` = `4096 / 4` = **1024 pointers**.
2. **Direct data** = `12 × 4 KiB` = **48 KiB**.
3. **Single-indirect data** = `1024 × 4 KiB` = **4 MiB**.
4. **Double-indirect data** = `1024² × 4 KiB` = `1,048,576 × 4 KiB` = **4 GiB**.
5. **Triple-indirect data** = `1024³ × 4 KiB` = `1,073,741,824 × 4 KiB` = **4 TiB**.

So the pointer tree's theoretical data capacity is:

```text
(12 + 1024 + 1024² + 1024³) × 4096 bytes
 = 4,402,345,721,856 bytes
 ≈ 4 TiB + 4 GiB + 4 MiB + 48 KiB
```

The first twelve blocks need no extra index-block read. To reach a block in the single-indirect region, the system follows one index pointer; double-indirect access follows two levels; triple-indirect follows three. In practice, caches keep frequently used metadata blocks in memory, and filesystem format limits may be lower than this arithmetic maximum.

> ⚠️ **Trap:** `4 KiB / 4 bytes = 1024` is the number of pointers in an index block, not the number of file bytes it represents. Each pointer reaches a separate 4 KiB data block, so a single-indirect block maps `1024 × 4 KiB = 4 MiB` of file content.

### 3.3 Hard links and symbolic links

Names and inodes are distinct, so two directory entries can refer to the same inode. That is a **hard link**. A symbolic link is a separate file-system object whose contents are a path string; path resolution follows that string to find the target.

```text
Hard links:                         Symbolic link:
"original" ---> inode 93           "shortcut" ---> symlink inode 120
"alias"    ---> inode 93                                  | contains "/x/original"
       same data and metadata                              +--> path lookup --> inode 93
```

| Property | Hard link | Symbolic (soft) link |
|---|---|---|
| Directory entry refers to | The same inode as the other name | A new symlink inode containing a path |
| Inode/data identity | Shared inode and data | Separate object; target has its own inode |
| Link count | Adding one increments target inode's link count | Increments symlink object's count, not the target's hard-link count |
| Remove original name | Other hard-link name still opens the file | Symlink may become dangling if its target path disappears |
| Across file systems | No; inode numbers are local to a filesystem | Yes, because it stores a path that can resolve elsewhere |
| Directories | Usually restricted to avoid cycles and preserve tree structure | Can point to directories; cycles are possible and traversal guards are needed |

`rm original` usually means “unlink this directory entry.” The inode and data remain reachable through another hard link. When the hard-link count reaches zero **and** no process still has the file open, the file system can reclaim the inode and its blocks. An open file can therefore continue to be read after its last name is removed; the open reference keeps it alive until close.

> ⚠️ **Trap:** A symlink does not keep the target alive. It stores a pathname, not the target inode. A hard link is another name for the same inode, not a copy of the file.

### 3.4 File descriptors, open-file table and VFS

When a process opens a path, the kernel resolves it and returns a small integer called a **file descriptor (fd)**. Conventionally, descriptors 0, 1 and 2 are standard input, standard output and standard error; the next available slot is often 3.

```text
Process A: FD table         System-wide open-file descriptions      In-memory inode cache
+---------+                 +------------------------------+         +-------------------+
| 0 ------|---------------->| stdin description            |         | inode 93          |
| 1 ------|                 |                              |         | metadata, cached  |
| 2 ------|                 +------------------------------+         +---------^---------+
| 3 ------|---------------->| file description: offset=40  |-----------------|
+---------+                 | flags, reference count        |
                            +------------------------------+

Process B may have fd 4 ----> a different open description (offset=0) ----> same inode 93
```

Three layers answer different questions:

1. **Per-process descriptor table:** Which integer fd does this process use, and which open description does it reference?
2. **System-wide open-file table / open-file description:** What are the access flags and current offset? How many descriptors refer to this open instance?
3. **In-memory inode/vnode table:** Which underlying filesystem object is this, and what metadata/data mapping is cached?

`fork()` duplicates the descriptor table entries so parent and child refer to the **same open-file description**. They therefore share its current offset: a read by one changes where the other reads next. Two separate `open()` calls normally create two open descriptions with independent offsets, even when both resolve to the same inode. `dup()` similarly creates another descriptor referring to the same open description.

The **Virtual File System (VFS)** is the kernel's common interface for different filesystem implementations. It presents operations such as lookup, open, read and write through shared abstractions (often called vnode/dentry/inode operations), then dispatches to the mounted filesystem. A path such as `/mnt/usb/a.txt` can cross from one filesystem implementation to another at a mount point without the application needing a different API.

> ⚠️ **Trap:** The inode identifies the underlying file; the open-file description carries the current offset. `fork()` shares the latter, while separate `open()` calls create separate offsets. Saying “the offset lives in the inode” is incorrect.

---

## 4. On-disk layout and following a pathname

A simple Unix-like filesystem divides a partition into fixed-size blocks (4 KiB is a common teaching example). It reserves regions for global information, allocation maps, inode records and file/directory contents.

```text
Partition (conceptual; sizes vary)
+----------+-------------+------------+----------------+----------------------+
| Super-   | Inode       | Data       | Inode table    | Data blocks          |
| block    | bitmap      | bitmap     | (file records) | (files + directories)|
+----------+-------------+------------+----------------+----------------------+
```

| Region | Purpose |
|---|---|
| Superblock | Describes the filesystem: size, block size, counts, layout and state needed to mount it. |
| Inode bitmap | One bit per inode (in a simple design) indicates allocated/free. |
| Data bitmap | Tracks allocated/free data blocks. |
| Inode table | Array/region of inode records; inode number locates a record. |
| Data blocks | Hold file bytes and directory entries; indirect pointer blocks may also live here. |

### 4.1 Read `/foo/bar.txt`: conceptual I/O trace

Assume the root directory is inode 2 and caches provide no relevant entries. Exact device requests vary by filesystem and caching, but the lookup logic is:

1. Read **root inode 2** to learn its type, permissions, size and directory data-block pointers.
2. Read the root directory's **data block(s)** and search for entry `foo`.
3. The entry says `foo` maps to an inode number. Read that **`foo` inode**.
4. Read `foo`'s directory data block(s) and search for `bar.txt`.
5. The entry gives the **`bar.txt` inode number**. Read that inode to obtain size and data pointers.
6. Follow the inode's direct or indirect pointers and read the **data block(s)** holding the requested bytes.

```text
inode 2 (/) -> root directory block: "foo" -> inode F
inode F     -> /foo directory block: "bar.txt" -> inode B
inode B     -> file block map -> requested bar.txt data block(s)
```

Each level is a name lookup followed by metadata and directory reads. Repeated path components and metadata are commonly cached, so a warm-cache lookup may avoid most physical I/O. This is why filesystem performance depends on both layout and caching, not just the number of pathname components.

### 4.2 Creating and writing a file

Creating `/foo/new.txt` and writing data changes more than the payload:

1. Resolve `/foo` and check permissions; read its inode and directory as needed.
2. Find a free inode; mark its bit in the **inode bitmap** and initialise the inode (type, owner, permissions, size, timestamps, link count, empty block map).
3. Add a `new.txt -> inode N` entry to `/foo`'s directory data; update the directory inode size/timestamps if required.
4. On first data allocation, find free block(s), mark them allocated in the **data bitmap**, write user bytes to the block(s), and update inode N's size and block pointers.
5. Persist changed metadata and data according to buffering, ordering, journaling and sync rules.

```text
directory entry + inode bitmap + inode + data bitmap + data block
       name map       allocation   metadata  allocation    payload
```

> ⚠️ **Trap:** “Create a file” is not just writing a new inode. The name must be inserted into its parent directory, the inode must be allocated and initialized, and later data writes also allocate blocks and update the inode's size/map. A crash between these writes can leave partial state.

---

## 5. Disk block allocation methods

The file system must map a file's logical block number (its position within the file) to a physical disk block. The allocation scheme controls how expensive that mapping is and how easily the file can grow.

| Method | How it maps blocks | Sequential speed | Random access | Fragmentation | File growth |
|---|---|---|---|---|---|
| Contiguous | Store start block + length; file occupies adjacent blocks | Excellent: few seeks and simple prefetch | Excellent: physical block = start + logical offset | External fragmentation; large free runs may be hard to find | Difficult if the following blocks are occupied; may need relocation |
| Linked | Each block points to the next block | Reasonable for full scan, though pointer chasing and seeks can hurt | Poor: must follow links from the start to reach block `n` | No external fragmentation; blocks can be anywhere | Easy to append by linking a new free block |
| FAT (linked-list improvement) | Next-block links kept in a File Allocation Table, often cached | Better traversal when FAT is cached; scattered data still seeks | Still follows chain (table lookup can help, but not direct physical mapping) | No external fragmentation; may have scattered blocks | Easy to extend chain; FAT itself consumes space and can be large |
| Indexed | Index block(s) hold pointers to file blocks; inode can have direct and indirect levels | Good, though index metadata may need reads | Good: locate the pointer for the logical block | No external fragmentation; internal waste in partly used blocks/indexes | Flexible until pointer capacity is reached; add index levels or structures |
| Extent-based | Store runs (start + length) of contiguous blocks | Excellent within each extent | Good: find the extent containing the logical offset | Less metadata and good locality; external fragmentation can still occur | Usually good: extend a run if space follows, else add another extent |

An **extent** compresses a run of block pointers: instead of listing blocks 100, 101, 102, 103 separately, record “start 100, length 4.” Modern filesystems such as ext4 commonly use extent-based mapping, often organized in trees for large or fragmented files.

> ⚠️ **Trap:** “Linked allocation has no fragmentation” means no *external fragmentation* requirement for one contiguous run. It does not mean zero wasted space: the last block can be partly empty, and scattered placement can make disk access slow.

---

## 6. Locality: Fast File System and block groups

On a rotating hard disk, seeking between distant locations is costly. If a directory and its files, or a file's consecutive blocks, are scattered across the disk, an otherwise simple read can require many mechanical seeks. The Fast File System (FFS) insight is to preserve **locality**: keep objects that are likely to be used together physically near each other.

```text
Disk address space
+----------------------+----------------------+----------------------+
| Block group 0        | Block group 1        | Block group 2        |
| super copy, bitmaps, | super copy, bitmaps, | super copy, bitmaps, |
| inode area, data     | inode area, data     | inode area, data     |
+----------------------+----------------------+----------------------+
```

The original FFS used cylinder groups based on disk geometry. Modern drives hide their physical geometry behind logical block addresses, so systems such as ext-family filesystems use **block groups**: consecutive address ranges that each manage local inode and data space. The allocator can place a directory and its files in the same group, and place a file's blocks near one another. Some filesystems keep redundant superblock copies for recovery from damage to one copy.

Locality is a policy, not a guarantee: a full or fragmented group may force allocation elsewhere. SSDs have no mechanical seek arm, but locality and compact metadata can still help caching, read amplification and overall I/O efficiency.

---

## 7. Crash consistency: `fsck` and journaling

File-system operations often update several persistent structures. Appending one block can require: write the payload block, mark that block allocated in the data bitmap, and update the inode's size and pointer. These are separate writes. A crash can happen between any two of them, so disk may reflect only a prefix or mixture of the intended updates.

Example: block 5 is newly allocated for a file.

| What reached disk before crash | Possible result |
|---|---|
| Data block only | New bytes are unreachable; effectively lost, but metadata may remain consistent. |
| Inode pointer, but no data/bitmap update | Inode points at stale/garbage bytes; bitmap says block is free. |
| Bitmap only | Block appears allocated but no inode owns it: leaked space. |
| Inode + bitmap, but not data | Structures agree but user may read old/garbage contents. |

The ideal is an atomic transition from the old consistent state to the new consistent state. Ordinary disks do not atomically commit all these independent blocks as one transaction.

### 7.1 `fsck`: inspect and repair after reboot

The traditional **file-system checker (`fsck`)** scans filesystem structures after an unclean shutdown. It compares allocation maps, inode references and directory connectivity, then attempts repairs: for example, mark an unreferenced block free or reconnect an orphaned inode. This can be slow on a large volume because it may need to inspect a great deal of metadata before normal use.

`fsck` can restore structural consistency, but it cannot always reconstruct the user's intended operation or recover payload bytes that were never written. A consistent filesystem is not the same as “every last acknowledged application change survived.”

### 7.2 Write-ahead logging / journaling

With **write-ahead logging (WAL)**, the filesystem records the intended update in a journal before overwriting the main filesystem structures. The journal acts like a short, recoverable work plan.

```text
1. Write journal records (metadata and possibly data)
2. Write commit record/block   <-- transaction is now committed in the log
3. Checkpoint: copy committed updates to their home blocks
4. Reclaim/reuse journal space
```

If a crash occurs before the commit record, recovery can discard the incomplete transaction. If it occurs after commit but before checkpointing finishes, recovery replays the committed log records to the home locations. The journal must itself be ordered and made durable correctly; otherwise it cannot provide the intended guarantee.

| Journal mode | What is logged before home update | Benefit | Cost / caveat |
|---|---|---|---|
| Data journaling | File data and metadata | Stronger protection against metadata and data being out of sync | More data writes; typically higher write cost. |
| Metadata journaling | Filesystem metadata; payload data is written separately | Faster common mode; protects structural consistency | Recent file contents may be lost or reordered after a crash, even if metadata recovers cleanly. |

The log can be replayed much faster than a complete scan, but journaling does not automatically mean every application write is durable, nor does it replace backups. Applications still use sync operations when they require a particular durability guarantee.

> ⚠️ **Trap:** A journal commit generally promises recovery of the filesystem transaction covered by that log mode. Metadata-only journaling does not necessarily preserve the newest file contents. “Journaled” is not synonymous with “all writes survive power loss.”

---

## 8. Common real-world file systems

| File system | Common association | Useful interview-level characteristics |
|---|---|---|
| FAT32 | Removable media and legacy compatibility | Simple and widely supported; a single file is limited to 4 GiB minus 1 byte. It lacks modern Unix/NT-style permissions and journaling. |
| NTFS | Windows system and data volumes | Supports large files/volumes, access-control lists, journaling and metadata features; mature recovery and security model. |
| ext4 | Common Linux filesystem | Journaling, extents, block groups, large-volume support and broad Linux tooling; evolved from ext2/ext3. |
| APFS | Apple platforms | Designed for flash/SSD-era devices; copy-on-write metadata, snapshots, cloning and strong encryption options. It uses crash-safe metadata techniques rather than being described simply as a traditional full-data journal. |

Exact capacity limits and feature behavior depend on implementation, format version and OS configuration. The interview answer should emphasize design tradeoffs and distinguishing features, not imply every deployment enables every option.

---

## Interview Q&A

**Q1. What does a file system do?**  
It maps persistent storage blocks into abstractions such as named files and directories, tracks metadata and free space, enforces access rules, and provides operations such as open/read/write/delete.

**Q2. What is an inode, and does it contain the filename?**  
An inode is a filesystem record containing an object's type, permissions, owner, size, timestamps, link count and data-block mapping. It does not contain the filename; a directory entry maps a name to an inode number.

**Q3. Work out the single-indirect capacity for 4 KiB blocks and 4-byte pointers.**  
An index block holds `4096 / 4 = 1024` pointers. Each points to a 4 KiB data block, so one single-indirect pointer maps `1024 × 4 KiB = 4 MiB` of file data.

**Q4. How do direct, single-, double- and triple-indirect pointers differ?**  
Direct pointers name data blocks immediately. A single-indirect pointer names one block of data pointers; double indirect adds one level of pointer blocks; triple indirect adds a third. Each extra level greatly expands capacity at the cost of metadata traversal.

**Q5. Hard link vs symbolic link?**  
A hard link is another directory name for the same inode and increments its link count; it normally cannot cross filesystems. A symlink is a separate inode containing a pathname; it can cross filesystems and dangles if the target path disappears.

**Q6. What does `rm` do, and when are blocks freed?**  
`rm` removes a directory entry via unlink. The inode/data are reclaimable when the hard-link count is zero and no process holds an open reference. Removing one hard-link name does not remove the file while another name remains.

**Q7. Why does a child process share a file offset with its parent after `fork()`?**  
The child receives a descriptor referring to the same open-file description, where the current offset is stored. Separate `open()` calls normally create separate open descriptions and independent offsets.

**Q8. What are the layers between an fd and the disk object?**  
The process descriptor table maps an integer fd to a system-wide open-file description (flags and offset), which refers to an in-memory inode/vnode representing the filesystem object and its block mapping.

**Q9. What does VFS provide?**  
A common kernel interface for pathname and file operations across different filesystem implementations. It dispatches operations to the filesystem mounted at the relevant path.

**Q10. Trace a read of `/foo/bar.txt`.**  
Read/lookup root inode and directory for `foo`; read `foo`'s inode and directory for `bar.txt`; read the file inode; follow its block pointers and fetch the requested data. Caches may eliminate many physical reads.

**Q11. Compare contiguous, linked and indexed allocation.**  
Contiguous allocation gives excellent sequential and random access but suffers external fragmentation and difficult growth. Linked allocation grows easily without external fragmentation but random access is slow. Indexed allocation stores block addresses in index structures, supporting direct access and flexible growth at the cost of index metadata.

**Q12. Why use extents?**  
An extent records a contiguous run as a start block and length, compressing many individual pointers and preserving locality. Multiple extents allow fragmented files to grow without requiring the entire file to move.

**Q13. What is the crash-consistency problem?**  
A logical operation may require multiple writes (data, bitmap, inode, directory), and a crash between them leaves only some writes durable. The resulting structures can disagree, leak blocks or point to garbage.

**Q14. `fsck` vs journaling?**  
`fsck` scans structures after a crash and repairs inconsistencies, which can be slow. Journaling records updates and a commit marker before home-block updates, then replays committed transactions after a crash.

**Q15. Does metadata journaling guarantee the latest file data survives?**  
No. It protects metadata consistency, while payload data may be written separately and can be lost or stale after a crash. Data journaling logs payload too, at greater write cost.

**Q16. What is the FFS/block-group locality idea?**  
Organize disk space into groups and place related inodes, directories and file blocks near one another. This reduces seek distance on HDDs and can also improve cache and I/O efficiency on other storage.

**Q17. Name distinguishing features of FAT32, NTFS, ext4 and APFS.**  
FAT32 is simple and compatible but has a roughly 4 GiB per-file limit; NTFS offers Windows journaling and access control; ext4 is a Linux workhorse with journaling, extents and block groups; APFS targets Apple flash storage with copy-on-write metadata, snapshots, clones and encryption.

## Self-check (cover and recall)

- [ ] I can define a file, metadata, directory and file descriptor from first principles.
- [ ] I can name common attributes and explain `open`, `read`, `write`, `lseek`, `fsync`, `close` and `unlink`.
- [ ] I can distinguish sequential, direct/random and indexed access.
- [ ] I can compare single-level, two-level, tree, acyclic-graph and general-graph directories, including the cycle problem.
- [ ] I can draw a directory entry pointing to an inode, and state clearly that the filename is in the directory, not the inode.
- [ ] I can calculate pointer fan-out and file capacity for direct, single-, double- and triple-indirect allocation using 4 KiB blocks and 4-byte pointers.
- [ ] I can explain hard-link counts, unlink behavior, dangling symlinks and filesystem boundaries.
- [ ] I can draw fd table → open-file description → in-memory inode, and explain `fork()` versus separate `open()` offsets.
- [ ] I can name the superblock, inode bitmap, data bitmap, inode table and data blocks and state what each tracks.
- [ ] I can narrate the lookup of `/foo/bar.txt` and list the metadata updates needed to create/write a file.
- [ ] I can compare contiguous, linked/FAT, indexed and extent allocation by sequential speed, random access, fragmentation and growth.
- [ ] I can explain locality and block groups, including the original HDD seek motivation.
- [ ] I can give a concrete partial-write crash example and compare `fsck`, metadata journaling and data journaling.
- [ ] I can give one distinguishing feature each for FAT32, NTFS, ext4 and APFS without claiming journaling makes every write durable.
