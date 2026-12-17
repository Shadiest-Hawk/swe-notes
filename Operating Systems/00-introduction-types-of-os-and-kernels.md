# 00. Introduction, Types of OS & Kernel Architecture

> Based on [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), and OSTEP [intro.pdf](./Resources/ostep/intro.pdf), [cpu-mechanisms.pdf](./Resources/ostep/cpu-mechanisms.pdf), [vmm-intro.pdf](./Resources/ostep/vmm-intro.pdf).

> **Interview TL;DR:** An operating system (OS) is the privileged software layer that makes hardware usable by programs: it gives them clean abstractions, arbitrates scarce resources, and isolates them from one another. Its kernel schedules CPU work, manages memory and devices, and exposes controlled services through system calls. OS “types” describe different workload and hardware goals: batch jobs, multiprogramming, time-sharing, multiple CPUs, distributed machines, real-time deadlines, networked or mobile devices, and virtual machines. A system call safely crosses from user mode into kernel mode; kernel architecture then decides which services live inside the kernel. Boot firmware initializes hardware and loads a bootloader, which starts the kernel and then the first user-space service manager.

---

## 1. What an operating system does — and why computers need one

### 1.1 The computer without an OS

A CPU can execute instructions, RAM can hold bytes, and devices can move data. None of those pieces by themselves provides a convenient shared computer. An application would need to know the exact disk controller commands, memory addresses, screen protocol, and device timing. Every application would duplicate that low-level code. A buggy or greedy program could overwrite another program’s memory or keep the CPU forever. There would be no common rules for sharing the printer, disk, or processor.

Think of a computer as a shared workshop. Hardware is the machinery; programs are workers. Without a manager, each worker must operate each machine directly, workers collide over tools, and one worker can damage another’s work.

### 1.2 Definition and placement

An **operating system** is system software that manages computer hardware and software resources and provides common services to applications. It is an intermediary between programs/users and hardware, hiding low-level complexity while allocating resources safely and efficiently.

```text
People / user interfaces
          │
Applications (browser, editor, game)
          │  system calls
          ▼
Operating system ── kernel + system services
          │
          ▼
CPU · RAM · storage · network · peripherals
```

The **kernel** is the privileged core that directly controls hardware. A **shell** is a command interpreter or graphical interface through which people launch and control programs. A shell is not the kernel: it asks the OS to do work.

### 1.3 Three foundational jobs

| Job | What it means | Everyday analogy | OS examples |
|---|---|---|---|
| **Abstraction** | Replace hardware details with easier, consistent objects | A standard power outlet hides the power station’s internals | Processes, files, virtual memory, sockets, device drivers |
| **Arbitration / resource management** | Decide who gets limited resources, when, and for how long | A fair queue for a shared workshop | CPU scheduling, memory allocation, disk and device queues |
| **Isolation and protection** | Keep one program’s actions and data from improperly affecting another | Locked rooms and supervised tool access | Address-space protection, permissions, privilege checks |

OSTEP groups the broad OS mission into **virtualization, concurrency, and persistence**. Virtualization gives each process an apparent private CPU and memory; concurrency coordinates many activities that overlap; persistence keeps data available beyond a program’s run, usually through files and storage. These connect directly to abstraction, arbitration, and protection.

> ⚠️ **Trap:** “The OS is just a user interface” misses the essential work. A GUI or shell is one way to interact; resource management, protection, and hardware abstractions are the operating system’s deeper role.

### 1.4 Goals and trade-offs

Common OS goals include **convenience** (make the machine easier to use), **efficiency** (use CPU, memory, and devices well), **fairness** (avoid indefinite starvation), **responsiveness** (give interactive users timely feedback), **reliability/security**, and **ability to evolve** as hardware and services change. These goals can conflict: favoring short interactive tasks may delay long jobs; strict isolation can add overhead; a real-time system may reserve capacity that lowers average throughput.

### 1.5 Worked walkthrough: one program reads a file

Suppose a text editor asks for `notes.txt`. The editor uses a file API rather than speaking directly to a disk controller. The kernel checks the process’s permissions, finds the file’s data through the file system, asks a storage driver/device to read blocks (or serves them from cache), and copies the requested bytes into the editor’s permitted memory. Other processes continue to receive CPU time, and cannot read the editor’s private memory without authorization. One ordinary action uses abstraction, arbitration, and isolation together.

---

## 2. Types of operating systems: what problem is each designed for?

The labels below describe different dimensions and are not all mutually exclusive. A modern phone, for example, is a mobile OS, supports multitasking, runs on multiple cores, and may host virtualized components.

### 2.1 From one job at a time to interactive sharing

| Type | Core idea and operation | Benefit | Limitation / examples |
|---|---|---|---|
| **Single-process** | Only one process is admitted/executed at a time; the classic simple model runs one job until it finishes | Simple control and little scheduling complexity | CPU waits during I/O; no useful overlap. Early personal systems such as basic MS-DOS are commonly cited (though actual DOS versions could support limited resident helpers) |
| **Batch-processing** | Users submit jobs, historically via cards/tapes; an operator groups similar jobs and runs batches without interaction during execution | Automates repetitive, high-volume work | Long turnaround; hard to prioritize a new urgent job; a slow I/O operation can leave CPU idle in a simple batch system. Payroll and overnight report jobs are modern batch workloads |
| **Multiprogramming** | Keep several jobs in memory. If one blocks for I/O, OS switches CPU to another ready job | Higher CPU utilization; hides I/O wait | Primarily a utilization strategy; user may not get quick interactive response. Requires memory protection and context switching |
| **Multitasking / time-sharing** | OS rapidly gives runnable processes time slices, preempting a process when its slice expires; users experience interactive concurrency | Responsive terminals/desktops and shared systems | Context switches and fairness policies cost time; no single task literally runs simultaneously on one core |

**Worked distinction:** On one CPU, Job A requests a disk read and blocks. Under multiprogramming, the OS runs Job B while the disk works, improving utilization. Under time-sharing, even if A is compute-bound, a timer can interrupt it after (say) 10 ms and let B run, improving responsiveness. “Multiprogramming” emphasizes keeping the CPU busy; “time-sharing” emphasizes interactive response through preemptive slices. A time-sharing system is generally multiprogrammed, but the emphasis differs.

> ⚠️ **Trap:** Multitasking on one core is concurrency, not simultaneous execution. The CPU alternates rapidly. **Parallel execution** requires more than one execution core/CPU (or another parallel unit).

### 2.2 Multiple processors, many computers, and deadlines

| Type | Core idea | Advantages | Challenges / examples |
|---|---|---|---|
| **Multiprocessing** | One computer has multiple CPUs/cores executing work in parallel under an OS | Throughput and parallel speed-up; may improve resilience if one processor fails | Coordination, synchronization, and shared-resource contention |
| **SMP** (symmetric multiprocessing) | Processors are peers and can run OS/user work; typically share memory and I/O | Flexible load balancing; common multicore server/desktop design | Shared memory contention and synchronization complexity |
| **AMP** (asymmetric multiprocessing) | Processors have assigned roles; a master may schedule/coordinate worker processors | Predictable specialization and simpler role assignment | Master can bottleneck; less flexible. Seen in specialized/legacy designs and some embedded arrangements |
| **Distributed OS / system** | Multiple autonomous networked computers cooperate and may be presented as a coordinated system | Scale, resource sharing, and potential fault tolerance | Network delay/failure, partial failures, and distributed coordination. Clusters and distributed computing platforms illustrate the setting; a distributed OS specifically aims for a unified OS view |
| **Network OS** | Each machine keeps its own OS identity; network services let machines share files, printers, logins, etc. | Clear machine boundaries; familiar client/server administration | Users/apps often know which remote machine provides a service. Examples: Windows Server, Unix/Linux servers with network services |
| **Real-time OS (RTOS)** | Correctness depends on producing a result before a timing deadline, not just producing the right value | Predictable bounded response | Requires careful worst-case timing and scheduling analysis. Used in industrial control, robotics, avionics, medical and automotive systems |

**SMP vs AMP:** “Symmetric” means peers; “asymmetric” means differentiated processor roles. Do not confuse AMP with asymmetric multiprocessing terminology in other contexts; here it is a processor organization.

**Hard vs soft real time:** A **hard** deadline miss is system failure or unacceptable (e.g., a flight-control response arriving after its safe window). A **soft** deadline miss degrades quality but may be tolerated (e.g., a late audio/video frame). Real-time does not necessarily mean “very fast”; it means predictably within a specified bound.

> ⚠️ **Trap:** Distributed computing is not simply “a computer with many CPUs.” Multiprocessing uses processors inside one computer; distributed nodes are separate machines connected by a network, with communication delays and independent failures.

### 2.3 Device-focused systems

| Type | Typical priorities | Examples and trade-offs |
|---|---|---|
| **Mobile OS** | Touch interaction, battery life, radios, sensors, app sandboxing, suspend/resume | Android and iOS; balances responsiveness, power use, and security |
| **Embedded OS** | A dedicated device function, small footprint, predictable operation | Router, camera, appliance, vehicle controller; may be a full RTOS or a compact general-purpose OS |
| **Single-purpose embedded firmware** | May provide only a scheduler, event loop, or direct control rather than a broad desktop-like OS | Small sensor/controller; minimal overhead, but fewer general services |

These categories overlap: a phone is mobile and embedded in the broad sense, but “mobile OS” usually emphasizes a general user-facing handheld platform, while “embedded OS” emphasizes a dedicated device role and constraints.

### 2.4 Hypervisors and virtual machines

A **virtual machine (VM)** is a software-created computer: a guest OS sees virtual CPUs, memory, disks, and devices. A **hypervisor** or **virtual machine monitor (VMM)** manages the real hardware and allocates it among guest OSes. It provides isolation so a guest behaves as though it owns a machine, while the hypervisor controls actual resources.

```text
Type 1 (bare-metal)                 Type 2 (hosted)
┌─────────┐ ┌─────────┐             ┌─────────┐ ┌─────────┐
│ Guest OS│ │ Guest OS│             │ Guest OS│ │ Guest OS│
└────┬────┘ └────┬────┘             └────┬────┘ └────┬────┘
     └──────┬─────┘                       └──────┬─────┘
  ┌─────────▼─────────┐                 ┌────────▼──────────┐
  │ Hypervisor / VMM  │                 │ Hypervisor app    │
  └─────────┬─────────┘                 └────────┬──────────┘
  ┌─────────▼─────────┐                 ┌────────▼──────────┐
  │ Physical hardware │                 │ Host OS            │
  └───────────────────┘                 └────────┬──────────┘
                                            ┌─────▼──────────┐
                                            │ Physical HW    │
                                            └────────────────┘
```

| | Type 1: bare-metal | Type 2: hosted |
|---|---|---|
| Runs on | Directly on physical hardware | As software on a host OS |
| Typical fit | Server consolidation, cloud infrastructure | Desktop development, testing, running another OS in a window |
| Examples | VMware ESXi, Hyper-V deployments, Xen | VirtualBox, VMware Workstation, Parallels Desktop |
| Trade-off | Direct hardware control and smaller host stack; operationally a dedicated virtualization layer | Convenient access to host drivers/apps; extra host layer can add overhead |

OSTEP’s key idea is **another level of virtualization**: a guest OS virtualizes memory for its processes, while the hypervisor maps guest “physical” memory onto real machine memory. Hardware virtualization support helps the hypervisor intercept privileged operations and keep control. VMs are useful for isolation, consolidation, and running different OSes on one machine.

> ⚠️ **Trap:** A VM is not just an application process. It contains a guest OS that believes it controls a computer; the hypervisor virtualizes hardware beneath it. Containers share the host kernel and are a different isolation mechanism.

---

## 3. Kernel, user space, and controlled privilege

### 3.1 User mode and kernel mode

Modern processors support at least two privilege levels. **User mode** restricts ordinary application code: it cannot execute privileged instructions, directly program devices, or freely access kernel memory. **Kernel mode** grants the OS core authority to manage hardware and protected state. A hardware **mode bit/privilege level** records the current execution privilege.

Applications run in **user space**, with their own protected address spaces and libraries. The kernel runs in **kernel space**. The boundary is enforced by the processor and memory-management hardware, not merely by a programming convention.

**Privileged instructions** include operations such as changing page-table configuration, disabling interrupts, or directly controlling devices. Exact instruction sets vary. If a user program attempts a privileged operation, the CPU raises an exception/trap rather than allowing it to take control.

### 3.2 Limited direct execution: a system call from start to finish

Most application instructions run directly on the CPU for speed. The OS does not interpret every instruction. It instead sets boundaries and regains control at specific events: system calls, exceptions, and interrupts. This approach is called **limited direct execution**.

Example: a program calls `write(fd, buffer, n)` to print text.

1. The program invokes a library wrapper, which places a system-call number and arguments in the agreed registers/stack.
2. A special **trap/system-call instruction** transfers control to a kernel entry point and changes the CPU to kernel privilege. This is a controlled transition, not an ordinary function call.
3. The kernel validates the call number, file descriptor, memory range, and permissions; it performs the requested work or returns an error.
4. The kernel places a return value/error code in the defined location, restores the process’s user context and privilege, then resumes after the system-call instruction.
5. If the device operation must wait, the process may block; the scheduler can run a different process until completion.

```text
User program                    Kernel                         Device
     │ write(fd, buf, n)            │                              │
     ├─ syscall number + args ─────▶│                              │
     │                         trap entry                          │
     │                    validate / authorize                      │
     │                              ├──── driver request ─────────▶│
     │                              │◀──── completion/interrupt ────┤
     │◀──── return value + user mode┤                              │
     │ continue                     │                              │
```

A **trap table** (often implemented as interrupt/exception vector tables) tells the processor where trusted handlers begin. The OS installs these entry points during boot. Because user code cannot choose an arbitrary privileged destination, it cannot use a system call to jump into the middle of kernel code.

> ⚠️ **Trap:** A system call is not simply a normal function call. A library wrapper may look like one, but the CPU executes a controlled privilege transition, and the kernel checks arguments before acting.

### 3.3 What the kernel manages

| Kernel responsibility | Examples |
|---|---|
| Process and thread management | Create/terminate, schedule, suspend/resume, synchronization and communication mechanisms |
| Memory management | Allocate/free memory, map virtual addresses, protect address spaces, track ownership |
| File-system management | Files/directories, permissions, mapping files to storage, caching and persistence coordination |
| I/O and device management | Drivers, device queues, interrupts, buffering, caching, spooling |
| Protection and security | Identity, access checks, privilege boundaries, isolation |
| Communication and timing | Inter-process communication, timers, signals, networking interfaces |

The kernel is not necessarily the whole OS. Utilities, shells, graphical environments, libraries, and service managers commonly run in user space and request kernel services.

---

## 4. Kernel architectures: where do OS services live?

The main design question is how much code runs with full kernel privilege. More kernel-resident code can make communication direct, but increases the amount of privileged code that must be trusted and debugged.

| Architecture | Organization | Strengths | Costs / examples |
|---|---|---|---|
| **Monolithic** | Most core services—processes, memory, file systems, networking, drivers—run in kernel space | Fast direct calls; low communication overhead | Large privileged code base; a faulty driver can crash/corrupt the kernel. Linux and traditional Unix are broadly monolithic (Linux supports loadable modules) |
| **Microkernel** | Kernel keeps a small core: low-level address spaces, scheduling, IPC; services/drivers often run as user-space servers | Smaller trusted core; service faults can be isolated/restarted; modularity | More message passing and user/kernel transitions can add latency and complexity. MINIX 3, QNX, seL4 are examples |
| **Hybrid** | Microkernel-inspired structure, but selected services/drivers remain in kernel for performance or compatibility | Mixes modular design with fast paths | Boundaries are less pure; still substantial privileged code. Windows NT family and Apple XNU (macOS/iOS) are commonly described as hybrid |
| **Exokernel** | Very small kernel securely multiplexes hardware; library OSes let applications manage abstractions/policies | Applications can specialize abstractions; minimal kernel policy | Complex application/library responsibility; uncommon outside research. MIT Exokernel is a research example |
| **Nanokernel** | Tiny low-level layer for primitive hardware/interrupt/processor functions, often beneath another OS layer | Small low-level mechanism layer | Term is used inconsistently; not a single standard architecture or widely comparable product category |

### 4.1 IPC and the performance/reliability trade-off

In a microkernel, a file-system server may run as a separate protected process. An application asks the server via **inter-process communication (IPC)**—usually message passing, sometimes shared memory. This adds a boundary crossing, validation, scheduling, and copying (depending on design). The benefit is that a file-system server crash need not automatically take down the core kernel. Shared memory can reduce copying but requires synchronization and careful access control.

Monolithic kernels often use direct procedure calls among kernel components, which is fast, but a bug in any privileged component can have broad impact. Modern systems mix approaches: modular drivers, fast paths, user-space services, and hardware protection.

> ⚠️ **Trap:** “Microkernel is always slower” and “monolithic is always unreliable” are overstatements. Performance depends on IPC design, hardware, and workload; reliability depends on implementation and fault containment. The architectural trade-off is where the boundary sits.

---

## 5. System calls and I/O data handling

### 5.1 Five common system-call categories

A **system call** is the controlled mechanism by which a user program requests a service requiring kernel authority. POSIX names below are illustrative; implementations and exact interfaces can differ.

| Category | What the program asks for | POSIX/Unix examples |
|---|---|---|
| **Process control** | Create, run, wait for, or end processes; manage memory | `fork()`, `execve()`, `exit()`, `waitpid()`, `mmap()` |
| **File management** | Create/open/read/write/close files and inspect/change attributes | `open()`, `read()`, `write()`, `close()`, `chmod()`, `lseek()` |
| **Device management** | Access or configure a device | `read()`, `write()`, `ioctl()`; devices often appear through file-like interfaces |
| **Information maintenance** | Read or set process/system information and time | `getpid()`, `uname()`, `clock_gettime()`, `alarm()` |
| **Communication** | Exchange data locally or across a network | `pipe()`, `socket()`, `send()`, `recv()`, `shm_open()`, `mmap()` |

Shell commands are not necessarily system calls. For example, `mkdir` is a user-space command/program that typically invokes a library wrapper such as `mkdir()` and ultimately requests a kernel service. A single command can make many system calls.

> ⚠️ **Trap:** `printf()` is a C library function, not itself the kernel system call; it may format/buffer text and eventually call `write()`. Likewise, `exec` replaces a process image; it does not by itself create a second process (a common Unix pattern is `fork()` followed by `execve()`).

### 5.2 Buffering, caching, and spooling

All three may temporarily hold data, but they solve different problems.

| Mechanism | Purpose | Scope / example |
|---|---|---|
| **Buffering** | Smooth a rate mismatch while data is in transit or produced/consumed in chunks | A video player holds upcoming bytes; a pipe buffers data between producer and consumer |
| **Caching** | Keep a copy of likely-to-be-reused data closer/faster so future access is quicker | Disk block/page cache, CPU cache, web cache |
| **Spooling** | Queue whole jobs for a device that serves jobs sequentially or is shared | Print spooler stores print jobs on disk; printer handles them one at a time |

**Walkthrough:** A print application submits a document. The spooler queues the job (spooling); data may be sent to the printer in chunks (buffering); the OS may retain recently read file blocks in RAM (caching). One workload can use all three at once.

> ⚠️ **Trap:** Buffering is about transfer/rate coordination; caching is about reuse; spooling is about queued jobs. “Temporary storage” alone does not distinguish them.

---

## 6. Booting and processor word size

### 6.1 From power-on to the first user-space service

The exact details vary by platform, but the familiar PC path is:

```text
Power on
   ↓
CPU reset → BIOS or UEFI firmware
   ↓
POST and hardware initialization
   ↓
Choose boot device; locate boot code
   ↓
Bootloader (e.g. GRUB / Windows Boot Manager)
   ↓
Load kernel (+ initramfs/initrd when used)
   ↓
Kernel initializes memory, drivers, devices, scheduler
   ↓
Start first user-space process (often init/systemd)
   ↓
Services, login screen, shell, applications
```

1. **Power on/reset:** CPU begins at a hardware-defined reset location and runs motherboard firmware.
2. **BIOS/UEFI:** Firmware initializes essential hardware and selects a boot device. UEFI is the modern firmware interface; BIOS is the older PC scheme.
3. **POST:** Power-On Self-Test checks basic components and reports serious failures such as missing or faulty memory. Firmware also discovers/configures hardware.
4. **Boot record/partition:** In legacy BIOS boot, firmware commonly loads boot code from the disk’s **MBR** (Master Boot Record). UEFI systems commonly use a **GPT** partition table and load an EFI executable from the EFI System Partition. GPT is a partition format, not itself a bootloader.
5. **Bootloader:** A small program such as GRUB or Windows Boot Manager loads the kernel (and often an initramfs containing early drivers/tools), may offer boot choices, then transfers control.
6. **Kernel initialization:** Kernel configures memory management, interrupts, scheduler, drivers and devices; mounts an initial/root file system.
7. **First user process:** Kernel starts a user-space service manager—commonly `systemd` on many Linux distributions—or another `init`. It launches services and eventually a login environment.

> ⚠️ **Trap:** Firmware does not usually load the entire OS directly. Firmware finds/starts a bootloader; the bootloader loads the kernel; the kernel starts user space. Also, MBR and GPT are partition/boot structures, whereas GRUB is a bootloader.

### 6.2 32-bit vs 64-bit: what the number means

“32-bit” and “64-bit” describe aspects of a processor/OS architecture, including register and address width. A 32-bit address has `2^32` possible bit patterns; a 64-bit address has `2^64`. In a byte-addressable 32-bit space, `2^32` addresses correspond to 4 GiB of address space in the simple model.

| Dimension | 32-bit architecture | 64-bit architecture |
|---|---|---|
| General register width (simplified) | 32 bits | 64 bits |
| Theoretical address patterns | `2^32` | `2^64` |
| Practical usable RAM | Often near 4 GiB per address space in classic configurations, with reservations/extensions varying by system | Far more than typical machines need; actual CPU/OS limits are lower than `2^64` and platform-dependent |
| Data operations | Naturally handles 32-bit quantities | Can handle wider values and more registers/address space, often beneficial for large workloads |
| Compatibility | 32-bit OS requires compatible CPU | 64-bit CPU usually supports 64-bit OS and often 32-bit apps/compatibility layers |

Address width is not a promise that a 64-bit machine can install `2^64` bytes of RAM. Real CPUs implement fewer address bits; chipsets, OS editions, firmware, and physical memory limit what is usable. A 64-bit instruction does not automatically make every program twice as fast: performance depends on workload, compiler, memory use, and architecture. A 32-bit CPU cannot run a 64-bit OS; a 64-bit CPU can often run 32-bit software if the OS provides compatibility support.

> ⚠️ **Trap:** `2^64` is the theoretical number of address values, not a realistic RAM capacity claim. Also distinguish CPU architecture, OS build, and application bitness; they are related but not identical.

---

## 7. Put the ideas together

A user launches a program through a shell or GUI. The kernel creates a protected process, maps its memory, and schedules it. The program runs directly on the CPU in user mode until it needs a privileged service—such as opening a file—then a system call transfers control to the kernel. The kernel checks permissions, coordinates memory, storage and devices, and returns a result. If the machine has several cores, processes may run in parallel; if several OSes share hardware, a hypervisor adds another resource-management layer. Firmware and boot software establish this machinery at startup.

```text
Application ── system call ──▶ Kernel ── driver ──▶ Hardware
     ▲                            │                    │
     └──── result / scheduled ─────┴──── interrupt ◀───┘

One OS shares hardware among processes.
A hypervisor shares hardware among guest operating systems.
```

---

## Interview Q&A

**Q1. What is an operating system?**
System software that manages hardware/software resources and provides common services and abstractions for applications, with convenience, efficiency, and protection as central goals.

**Q2. Why do we need an OS?**
Without one, every application must include hardware-specific control code, programs can monopolize shared resources, and one program can corrupt another’s memory. The OS centralizes hardware access, schedules resources, and enforces isolation.

**Q3. Name the three foundational OS functions.**
Abstraction (simple interfaces over hardware), arbitration/resource management (allocate scarce resources), and isolation/protection (contain programs and enforce permissions).

**Q4. Multiprogramming vs multitasking?**
Multiprogramming keeps multiple jobs in memory and switches when one blocks, especially to keep the CPU busy. Multitasking/time-sharing also preempts running work using time slices to improve interactive responsiveness. They overlap; the emphasis differs.

**Q5. Does multitasking mean parallelism?**
Not necessarily. One core can interleave tasks to provide concurrency; true simultaneous CPU execution requires multiple cores/processors.

**Q6. SMP vs AMP?**
SMP processors are peers and can run OS/user work, often sharing memory. AMP assigns processors different roles, such as a coordinating master and workers.

**Q7. Hard vs soft real-time?**
A hard deadline miss is unacceptable or a failure; a soft deadline miss lowers quality but is tolerated. Real-time emphasizes bounded, predictable timing rather than raw speed.

**Q8. Network OS vs distributed OS?**
A network OS connects separately identifiable machines through services such as remote files and printers. A distributed OS aims to coordinate separate nodes and present a more unified system view.

**Q9. What does the kernel do, and how is it protected?**
It manages processes, memory, files, devices, and protection. CPU privilege modes and memory protection prevent user-mode applications from executing privileged operations or accessing kernel memory directly.

**Q10. Walk through a system call.**
A user program places a call number/arguments, executes a trap instruction, enters a kernel handler at elevated privilege, gets validation and service, then receives a return value as execution resumes in user mode.

**Q11. Monolithic vs microkernel?**
A monolithic kernel runs most services in privileged kernel space, enabling fast direct communication but enlarging the trusted code base. A microkernel keeps a small core and moves services to protected user-space servers, improving fault isolation at the cost of IPC/transition overhead.

**Q12. What is IPC, and why does a microkernel use it?**
Inter-process communication lets isolated processes exchange messages or shared data. Microkernels use IPC so user-space services such as file systems can request work from one another without placing every service in the privileged core.

**Q13. Distinguish a system call from a library call.**
A library call executes in user space and may format data or wrap one or more system calls. A system call crosses into the kernel for an authorized service. `printf()` may eventually issue `write()`.

**Q14. Buffering vs caching vs spooling?**
Buffering smooths data transfer/rate differences; caching keeps reusable copies for faster later access; spooling queues complete jobs for a shared/sequential device such as a printer.

**Q15. Outline the boot process.**
Power-on runs BIOS/UEFI firmware, which performs POST and chooses a boot device. Boot code/partition information leads to a bootloader such as GRUB, which loads the kernel; the kernel initializes hardware and starts the first user-space process, often `systemd` on Linux.

**Q16. Is GPT a bootloader?**
No. GPT describes disk partitions. UEFI commonly loads an EFI boot application from an EFI System Partition; that bootloader then loads the kernel.

**Q17. What is the difference between a Type 1 and Type 2 hypervisor?**
Type 1 runs directly on physical hardware; Type 2 runs as software on a host OS. Both allocate virtual hardware to guest OSes.

**Q18. Does 64-bit mean the computer can use `2^64` bytes of RAM?**
No. `2^64` is the theoretical number of address patterns. Practical CPU, OS, chipset, and physical-memory limits are much lower; classic 32-bit address spaces have `2^32` byte addresses, or 4 GiB before reservations and other limits.

---

## Self-check (cover and recall)

- [ ] I can define an OS and explain what breaks without one.
- [ ] I can explain abstraction, arbitration/resource management, and isolation/protection using a concrete example.
- [ ] I can relate virtualization, concurrency, and persistence to everyday OS services.
- [ ] I can distinguish single-process, batch, multiprogramming, and time-sharing systems.
- [ ] I can explain concurrency vs parallelism and compare SMP with AMP.
- [ ] I can compare distributed OS, network OS, RTOS, mobile OS, and embedded OS.
- [ ] I can explain hard vs soft deadlines with a concrete example.
- [ ] I can draw Type 1 and Type 2 hypervisor stacks and describe the guest/host boundary.
- [ ] I can explain user/kernel mode, the mode bit, privileged instructions, traps, and system-call return.
- [ ] I can list kernel responsibilities and distinguish kernel, shell, user space, and the whole OS.
- [ ] I can compare monolithic, microkernel, hybrid, exokernel, and nanokernel designs, including IPC trade-offs.
- [ ] I can name the five system-call categories and give POSIX examples for each.
- [ ] I can distinguish library calls from system calls and explain `printf()` vs `write()`.
- [ ] I can compare buffering, caching, and spooling with the print-job walkthrough.
- [ ] I can recite the boot path from power-on through firmware, bootloader, kernel, and init.
- [ ] I can explain `2^32` vs `2^64` while stating why theoretical address space is not actual RAM capacity.
