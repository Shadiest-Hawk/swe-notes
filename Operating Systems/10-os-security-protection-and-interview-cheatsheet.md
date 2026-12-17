# 10. OS Security, Protection & Master Interview Cheatsheet

> Based on [OS Complete Notes Shivansh-Vasu.pdf](./Resources/OS%20Complete%20Notes%20Shivansh-Vasu.pdf), [OS_Full_Notes.pdf](./Resources/OS_Full_Notes.pdf), and OSTEP: [security-intro.pdf](./Resources/ostep/security-intro.pdf), [security-authentication.pdf](./Resources/ostep/security-authentication.pdf), [security-access.pdf](./Resources/ostep/security-access.pdf).

> **Interview TL;DR:** Protection controls how processes and users share system resources according to policy; security defends those resources against misuse, including malicious actors. Security aims to preserve confidentiality, integrity, and availability. The OS enforces identity, privilege, memory isolation, and access-control decisions, but the policy and trusted code must also be sound. Remember the chain: authenticate who is asking, authorize what they may do, mediate the access, and limit the damage with least privilege and layered defenses.

---

## 1. Protection and security: related, not interchangeable

An operating system has many users and processes sharing CPU, memory, files, devices, and network interfaces. **Protection** is the set of mechanisms that regulate this sharing: a process should access only the memory and files it is permitted to use. **Security** is the broader goal of resisting accidental and deliberate compromise, including attacks from outside and misuse by insiders. Protection is one important tool for security.

Think of an apartment building. The building's locks and rules about which key opens which door are protection mechanisms. Security also asks whether keys can be copied, whether the front door is watched, and whether a fire or power failure can make the building unusable.

### 1.1 The CIA triad

| Goal | Meaning | OS example | Failure example |
|---|---|---|---|
| **Confidentiality** | Only authorized parties can read information | Per-user file permissions; process memory isolation | A process reads another user's private key |
| **Integrity** | Data and system state change only in authorized, correct ways | File ownership, protected kernel memory, signed updates | Malware alters a system binary |
| **Availability** | Authorized users can use the service when needed | Resource limits, scheduling, redundancy, recovery | A fork bomb consumes every process slot |

A security design often trades among goals. Encryption can protect confidentiality while making recovery harder if keys are lost. A strict permission rule can protect integrity but block legitimate work. State the goal being protected before proposing a mechanism.

### 1.2 Least privilege and the trusted computing base

**Principle of least privilege:** give each user, process, and component only the permissions it needs, for only as long as it needs them. A photo viewer normally needs read access to selected images, not every file on the machine. If it is compromised, narrow permissions limit the damage.

The **trusted computing base (TCB)** is the hardware, software, and configuration that must work correctly for the security policy to hold. It commonly includes the CPU's privilege mechanisms, kernel, security-critical drivers, and authentication/access-control components. A smaller TCB is easier to inspect and reason about; every added privileged component creates another place where a bug can break the guarantees.

> ⚠️ **Trap:** Least privilege reduces consequences; it does not prove a program bug-free. The TCB is the trusted portion required for enforcement, not every program installed on the computer.

---

## 2. Hardware protection: why user code cannot simply do anything

A user program needs services such as reading a file or sending a packet, but direct unrestricted access to hardware would let it overwrite the kernel or another process. CPUs therefore provide execution modes and privileged operations.

### 2.1 Kernel mode and user mode

On common architectures, the OS kernel runs with high privilege (often described as **Ring 0**) and applications run with lower privilege (often **Ring 3**). The exact ring model varies by CPU; the interview-level distinction is privileged kernel mode versus restricted user mode.

```text
User process (restricted mode)
       | system call / exception
       v
Kernel (privileged mode) ---- controls ----> memory, devices, process table
       |
       +---- validates request, performs operation, returns to user mode
```

Instructions that alter page tables, configure devices, disable interrupts, or change CPU mode are **privileged instructions**. User code attempting one directly traps into the OS or is rejected. To request a protected operation, it makes a **system call**: the CPU switches into kernel mode at a controlled entry point, the kernel validates arguments and permissions, performs the operation, then returns.

**Memory isolation** uses hardware address translation and page permissions. Each process sees its own virtual address space; the kernel configures mappings so one process cannot normally read or write another process's pages or kernel-only pages.

> ⚠️ **Trap:** A system call is not a normal function call into arbitrary kernel code. Hardware-controlled entry and kernel validation are part of the protection boundary. A kernel bug can still undermine that boundary.

---

## 3. Access control: mapping subjects to objects and allowed actions

Access control answers whether a **subject** (user, process, or role) may perform an operation on an **object** (file, device, memory region, socket). Rights are actions such as read, write, execute, or append.

### 3.1 Access matrix

The **access matrix** is the conceptual model: rows are subjects, columns are objects, and each cell contains the rights that subject has over that object.

| Subject / Object | `notes.txt` | `payroll.csv` | Printer |
|---|---|---|---|
| Alice | read, write | — | use |
| Bob | read | read | use |
| Backup service | read | read | — |

The matrix is easy to understand, but a real system may have too many subjects and objects to store a mostly empty matrix directly. Two common ways to represent its nonempty entries are ACLs and capabilities.

### 3.2 ACLs versus capability lists

An **access control list (ACL)** is attached to an object and lists which subjects have which rights. It is like a guest list on a particular door. To ask “who can read this file?”, inspect its ACL. Revocation is convenient: remove a subject's entry. Auditing all the objects one user can access is harder because many object lists must be searched.

A **capability list** is associated with a subject and contains unforgeable references (capabilities) that name objects and permitted operations. A capability is like a specific key: possession grants the encoded access. It is convenient to ask “what can this process access?” and can support safe delegation. Revocation is harder when a capability has already been copied; systems use indirection, expiration, or revocation lists to manage this.

| Property | ACL (object-centered) | Capability (subject-centered) |
|---|---|---|
| Stored with | Object | Subject/process |
| Direct question | Who may access this object? | What may this subject access? |
| Revocation | Usually straightforward at object | Harder if tokens were copied/delegated |
| Delegation | Requires changing object policy | Passing a restricted capability can delegate access |
| Main risk | Broad or mistaken ACL entries | Leaked/stolen capability |

**Confused deputy:** a privileged program (the deputy) is tricked into using its own authority on behalf of a caller who lacks that authority. Suppose a print service can write to protected system files and a user supplies a filename. If the service blindly uses its authority to write that path, it may overwrite a file the user could not access. Capabilities help by making the caller provide an explicit, unforgeable reference to the intended object and limiting the rights used. They do not automatically eliminate every design flaw.

### 3.3 Unix file permissions and `setuid`

Unix-like systems commonly display three permission bits for each of three classes: **user/owner**, **group**, and **other**. `r` means read, `w` write, and `x` execute (for a directory, execute means search/traverse). For files, the octal digits encode bit values `r=4`, `w=2`, `x=1`.

```text
chmod 755 program
  owner: 7 = 4+2+1 = rwx
  group: 5 = 4+0+1 = r-x
  other: 5 = 4+0+1 = r-x
```

Thus `644` is typically owner read/write and everyone else read-only; `700` is owner-only full access. These are defaults/examples, not universal best settings: directories and sensitive data need context-specific permissions.

The **setuid** permission bit on an executable can make it run with the file owner's effective identity (often root), granting temporary extra authority. This is useful for narrowly scoped operations but dangerous: a bug in a setuid program can expose the owner's privileges. Keep such programs small, carefully validate inputs, and avoid unnecessary privileged work.

> ⚠️ **Trap:** `chmod 755` does not mean “owner has five permissions.” Each octal digit is the sum of the three permission bits for one class. Also distinguish a file's owner from the user who launched a setuid program.

---

## 4. Authentication and authorization

**Authentication** asks, “Who are you?” **Authorization** asks, “What are you allowed to do?” The OS may authenticate a user at login, then check authorization each time that identity accesses a file or service. Being authenticated does not imply permission to every resource.

### 4.1 Password storage done safely

Storing plaintext passwords is catastrophic: a database leak immediately reveals every password. Storing a fast unsalted hash is also inadequate. Attackers can hash guesses rapidly, and **rainbow tables** precompute hashes for common passwords so the same work can be reused across users.

Instead, store a unique random **salt** with each password and a deliberately **slow password-hashing function** result. On login, the system applies the same function to the entered password and salt, then compares results. Salts prevent precomputed tables and make identical passwords produce different stored values; a slow, tunable function raises the cost of each guess. **bcrypt** and **Argon2** are examples of password-hashing algorithms. A salt is not secret and does not make a weak password strong.

### 4.2 Multi-factor authentication

MFA combines independent factor types:

- **Something you know:** password or PIN.
- **Something you have:** hardware security key, authenticator device, or token.
- **Something you are:** biometric characteristic such as fingerprint.

Two passwords are still one factor type. MFA helps when one factor is stolen, though phishing-resistant methods and recovery procedures matter too.

> ⚠️ **Trap:** Hashing is one-way verification, not encryption. Encryption is designed to be reversed with a key; password hashes should be expensive to guess and are not “decrypted” at login.

---

## 5. Common threats and operating-system defenses

### 5.1 Buffer overflow / stack smashing

A buffer is a fixed-size region of memory. If a program copies more input bytes than fit, extra bytes can overwrite nearby data. In a stack overflow, an attacker may corrupt control data such as a saved return address and redirect execution. The root cause is unsafe bounds handling; mitigations make exploitation harder or constrain what injected code can do.

| Defense | What it does | Limitation |
|---|---|---|
| **NX / DEP** | Marks stack or data pages non-executable | Does not prevent corruption or code-reuse attacks |
| **ASLR** | Randomizes locations of code, stack, heap, and libraries | Information leaks can reveal addresses; entropy varies |
| **Stack canary** | Places a secret guard value near control data; checks before return | Does not protect every memory object or all corruption paths |

Use memory-safe languages and bounds-checked APIs where possible; these address the cause more directly. The hardware/OS defenses are layered mitigations.

### 5.2 Privilege escalation and TOCTOU

**Privilege escalation** occurs when a user or process gains authority beyond what policy intended. It may exploit a kernel or application bug, unsafe configuration, or an overpowered setuid program. Least privilege limits the starting authority and the damage of compromise.

A **time-of-check to time-of-use (TOCTOU)** race happens when a program checks a condition, then later uses the resource after an attacker has changed it. Example: a privileged program checks that a path points to a safe file; before it opens the path, an attacker replaces it with a symbolic link to a sensitive file.

```text
check(path is safe) ---- attacker swaps path ---- use(path)
```

Prefer atomic operations that combine checking and use, operate on already-open file descriptors, and avoid trusting mutable names across the gap.

### 5.3 Denial of service and fork bomb

A **denial-of-service (DoS)** attack consumes a scarce resource—CPU, memory, process slots, disk, or network capacity—so legitimate users cannot get service. A **fork bomb** repeatedly creates processes until the process table and CPU are overwhelmed. A classic shell form is `:(){ :|:& };:`; do not run it on a real machine.

Resource limits such as `ulimit` can cap per-user processes or file sizes; **cgroups** can constrain groups of processes by CPU, memory, and other resources. Rate limits, quotas, monitoring, and graceful degradation help availability. Limits must be configured so legitimate workloads can still run.

### 5.4 Malware and related attacks

| Name | How it spreads or acts | Typical consequence |
|---|---|---|
| **Virus** | Attaches to a host file/program and spreads when it runs or is shared | Corruption, payload execution |
| **Worm** | Self-propagates across systems, often over a network | Rapid infection and resource use |
| **Trojan** | Masquerades as useful/legitimate software | Installs malicious behavior or steals data |
| **Ransomware** | Encrypts or blocks access to data and demands payment | Loss of availability; possible data theft |
| **Rootkit** | Hides malicious presence and may alter privileged system components | Persistent, difficult-to-detect control |

A **man-in-the-middle (MitM)** attack intercepts or alters communication between parties; authenticated encryption and certificate validation help defend against it. **SQL injection (SQLi)** is an application-layer input-handling flaw where untrusted text changes a database query's meaning; parameterized queries are the core mitigation. These are not all OS bugs, but OS isolation, patching, permissions, and process containment affect how much damage a compromised app can do.

---

## 6. Master OS rapid-revision cheatsheet

### 6.1 Formula reference

| Topic | Formula / rule | Variables and interview note |
|---|---|---|
| Turnaround time | `TAT = Completion time − Arrival time` | Total time from arrival to completion |
| Waiting time | `WT = TAT − CPU burst time` | For simple single-burst scheduling; account for I/O in richer models |
| Response time | `RT = First CPU start time − Arrival time` | Time until first response, not total completion |
| TLB EAT | `EAT = h(ε + m) + (1−h)(ε + 2m)` | `h` hit ratio, `ε` TLB lookup time, `m` memory access time; assumes one memory access on hit and two on miss, ignoring page faults |
| Address split | `virtual address bits = VPN bits + offset bits` | For page size `2^d` bytes, offset is `d` bits; VPN uses remaining virtual-address bits |
| Single-level page table size | `number of virtual pages × PTE size` | `2^(VA bits − offset bits) × PTE bytes`; actual systems often use multi-level/sparse tables |
| Inode max file size | `block_size × (direct + single_indirect×P + double_indirect×P² + triple_indirect×P³)` | `P = pointers per indirect block = block_size / pointer_size`; filesystem-specific |
| Disk access time | `seek time + rotational latency + transfer time` | Average rotational latency is about half a rotation for random placement; controller/queue delays may add more |

> ⚠️ **Trap:** Formula answers require assumptions. State whether arrival times, context-switch costs, page faults, multilevel page tables, or disk queueing are included.

### 6.2 Twelve classic confusions and interview traps

| Pair | Distinction to say clearly |
|---|---|
| **Process vs thread** | Process owns an address space/resources; threads are execution paths that share a process's address space and resources. |
| **Mutex vs binary semaphore** | Mutex is ownership-based mutual exclusion (owner unlocks); binary semaphore is a 0/1 signaling/synchronization primitive and need not have ownership semantics. |
| **Semaphore vs monitor** | Semaphore is a low-level counter plus wait/signal operations; monitor packages shared state with mutually exclusive procedures and condition variables. |
| **Deadlock vs starvation vs livelock** | Deadlock: wait cycle, no progress; starvation: one waits indefinitely while others progress; livelock: participants keep reacting/changing state but make no useful progress. |
| **Internal vs external fragmentation** | Internal: wasted space inside an allocated unit; external: free space exists but is split into unusable noncontiguous holes. |
| **Paging vs segmentation** | Paging uses fixed-size pages/frames and avoids external fragmentation; segmentation uses variable-size logical regions and can suffer external fragmentation. |
| **Hard link vs soft link** | Hard link is another directory entry for the same inode/data; symlink is a separate file storing a path and can dangle. |
| **Zombie vs orphan process** | Zombie has exited but parent has not collected its status; orphan is still running after its parent exits and is adopted/reparented. |
| **Monolithic vs microkernel** | Monolithic kernel keeps many services in kernel space; microkernel moves more services to user space, trading isolation/modularity against IPC overhead and complexity. |
| **Programmed I/O vs interrupt vs DMA** | Programmed I/O polls and transfers via CPU; interrupt I/O lets device signal readiness; DMA transfers blocks between device and memory with limited CPU involvement. |
| **ACL vs capability** | ACL is object-centered: who may access this object? Capability is subject-centered: what object/right tokens does this subject possess? |
| **Unsafe vs deadlocked state** | Unsafe means no guaranteed safe completion sequence under current allocation; deadlocked means processes are actually stuck waiting in a cycle. An unsafe state is not necessarily already deadlocked. |

---

## Interview Q&A

**Q1. Protection versus security?** Protection is the OS mechanism for enforcing resource-sharing rules. Security is the broader goal of preventing compromise and preserving confidentiality, integrity, and availability.

**Q2. What are the CIA goals?** Confidentiality restricts reading, integrity restricts unauthorized changes, and availability keeps services usable by authorized users.

**Q3. Why use least privilege?** It limits what a process can do if it has a bug or is compromised, reducing the blast radius.

**Q4. What is the TCB?** The hardware, software, and configuration that must be trusted for the system's security enforcement to work correctly.

**Q5. Why does the CPU have user and kernel modes?** To prevent applications from directly executing privileged operations; system calls provide a controlled, validated route to kernel services.

**Q6. ACL versus capability?** An ACL is attached to an object and lists permitted subjects; a capability is an unforgeable subject-held reference encoding object and rights. ACLs simplify per-object revocation; capabilities enable explicit delegation but complicate revocation.

**Q7. Explain the confused deputy.** A privileged program misuses its own authority for a caller who lacks that authority, often because the caller can influence which resource the program accesses.

**Q8. Authentication versus authorization?** Authentication establishes identity; authorization decides what that identity can do.

**Q9. Why salt and slow password hashes?** Unique salts defeat reusable precomputed tables and reveal duplicate passwords less directly; slow, tunable hashing makes each offline guess more expensive.

**Q10. How do NX, ASLR, and canaries differ?** NX blocks execution from data pages, ASLR obscures memory locations, and canaries detect some stack corruption before a function returns. They are complementary mitigations.

**Q11. What is TOCTOU?** A race where a resource changes between a security check and later use; atomic operations or stable file descriptors close the gap.

**Q12. What is the difference between DoS and a fork bomb?** DoS is the broad goal of exhausting resources or otherwise denying service; a fork bomb is one process-creation technique that can cause local DoS.

**Q13. Zombie versus orphan?** A zombie has terminated but still has an uncollected process-table entry; an orphan is alive after its parent exits and is reparented.

**Q14. Unsafe state versus deadlock?** Unsafe means the system cannot guarantee a safe completion order; deadlock means processes are currently blocked in a cycle. Unsafe does not imply deadlocked.

**Q15. What does a TLB hit ratio change in EAT?** A higher hit ratio reduces the average address-translation cost; with a miss, the page table generally requires an additional memory access before the requested data access.

## Self-check (cover and recall)

- [ ] I can explain protection, security, CIA, least privilege, and TCB with a concrete example.
- [ ] I can draw the user-mode → system-call → kernel-mode path and explain privileged instructions and memory isolation.
- [ ] I can construct an access matrix and explain how ACL and capability representations differ.
- [ ] I can describe the confused deputy and why capabilities can help with explicit delegation.
- [ ] I can decode `chmod 755`, explain directory `x`, and describe the risk of setuid.
- [ ] I can distinguish authentication from authorization and explain salted slow password hashing and MFA.
- [ ] I can describe buffer overflows and the separate roles and limits of NX, ASLR, and stack canaries.
- [ ] I can explain privilege escalation, TOCTOU, DoS, fork bombs, `ulimit`, and cgroups.
- [ ] I can distinguish virus, worm, Trojan, ransomware, and rootkit, and relate MitM and SQLi to system security.
- [ ] I can state the assumptions behind the scheduling, TLB, address-space, inode, and disk formulas.
- [ ] I can explain each of the twelve classic OS confusions in one or two sentences.
- [ ] I can answer all 15 questions aloud without reading this note.
