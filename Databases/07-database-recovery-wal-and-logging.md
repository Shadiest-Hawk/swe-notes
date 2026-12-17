# 07. Recovery & WAL

> Based on LEC-13 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) and Part 16 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf)
>
> **Interview TL;DR:** Recovery is the procedure that runs after a crash to put the database back to a state where every committed transaction is fully present and every uncommitted transaction is fully absent. LEC-13 presents two families: **shadow copying** (keep two copies, do all updates on the new copy, and flip one on-disk pointer atomically — that flip *is* the commit point) and **log-based recovery** (record every change in a log on stable storage first, then apply it). Real systems use the log family via Write-Ahead Logging (WAL): the log record describing a change and its commit is flushed to stable storage *before* the changed data page is allowed to reach disk, and before success is reported to the client. On restart, the engine replays the log on disk: committed work is redone if missing from disk, uncommitted work is undone where that makes sense, checkpoints bound how much log must be scanned, and backups are the only answer when the disk itself is gone.

---

## 1. The Problem, From Zero: Why a Crash Can Corrupt Data

### 1.1 Intuition: a notebook and a desk

Imagine a shopkeeper who keeps two copies of the accounts:

- a **desk sheet** (the working copy, easy to scribble on, easy to lose), and
- a **godown register** (the permanent record, slower to write, survives a fire on the desk).

A transaction is a set of scribbles across several sheets that must take effect together or not at all. Recovery is the morning ritual after a storm: look at the godown register, work out which sets of scribbles were *declared finished*, make sure those are in the permanent copy, and wipe out any half-finished scribbles that leaked into it.

Formal definitions, because the analogy will be useful repeatedly:

| Term | Precise meaning |
|---|---|
| **Volatile storage** | Memory (RAM) and caches. Fast, but contents are lost on power loss / process crash. |
| **Non-volatile / stable storage** | Disk (and its own write cache). Slow, but contents survive a crash, assuming the disk and the writes that reached it survive. |
| **Buffer pool / page cache** | The RAM area where the DBMS keeps recently used disk *pages* (fixed-size blocks, commonly 8 KB in PostgreSQL, 16 KB in InnoDB). Reads and writes happen here first. |
| **Dirty page** | A page in the buffer pool whose in-memory copy differs from its on-disk copy. |
| **Flush / evict** | Writing a dirty page from the buffer pool back to disk, freeing the buffer slot. |
| **Log (WAL file)** | A sequential, append-only file of small records describing changes. It lives on disk and is the DBMS's diary of "what I was about to do, and what I finished doing". |

The key tension: **disks are slow, RAM is fast**, so a real DBMS does *not* write every update straight to the data file. It updates the page in RAM and hopes to flush it later, in a batch, when convenient. That laziness is exactly what a crash punishes — unless the log covers it.

### 1.2 The two guarantees recovery must deliver

You met these in the transactions note (File 02 of this series); recovery is *how* they are made true after a crash, so the one-paragraph version:

- **Durability** — once `COMMIT` succeeds and the client is told "done", that transaction's effects must survive a crash (within the limits in §11 — disk itself dying is a different story).
- **Atomicity** — a transaction that did *not* commit must leave **no trace at all**: not "mostly applied", not "applied except the last step". Its partial updates must be rolled back during recovery just as they would be on a voluntary `ROLLBACK`.

In the DBMS architecture this work belongs to the **recovery component / recovery manager** — the part responsible for implementing atomicity and durability when transactions fail or the system crashes (LEC-13). It has two classic strategies, taken in LEC-13's order: shadow copying (§3, no log at all) and log-based recovery (§4–§7).

Recovery therefore has exactly two jobs, applied to every transaction found in the log at restart:

```text
committed     -> ensure its effects ARE in the database   (redo if missing)
not committed -> ensure its effects are NOT in the database (undo if present)
```

Everything else in this note — WAL, checkpoints, ARIES, backups — exists to make those two jobs possible, fast, and safe.

---

## 2. Failure Taxonomy: What Broke, and What Is Lost Where

"The system crashed" is not one failure. *Where* the failure happened decides what information is lost, and therefore which recovery tool can work. Interns who blur these three lose the follow-up question every time.

| Failure type | Example causes | What is lost | What survives | Recovery tool |
|---|---|---|---|---|
| **Transaction failure** | Deadlock victim aborted, constraint violation, application bug, user issues `ROLLBACK` | Nothing on disk; only the transaction's in-memory work is discarded | Disk data, log, all other transactions | Ordinary abort/rollback using undo information — no restart needed |
| **System failure** | Power loss, OS crash, DBMS process crash, `kill -9` | **All volatile storage**: buffer pool, in-memory dirty pages, OS caches not yet flushed | Whatever had actually reached disk: data pages already flushed + log flushed so far | **Crash recovery**: shadow pointer (§3) or log replay (§5–§9) |
| **Media failure** | Disk dies, filesystem corruption, accidental `rm` of data files, ransomware | The data files themselves (and the log, if it was on the same disk) | Backups, archived logs, replicas — *if you made them* | Restore from backup + replay archived logs (§10) |

### 2.1 The memory-hierarchy picture worth drawing in an interview

```text
        FAST, VOLATILE (lost on crash)              SLOW, STABLE (survives crash)
  ┌───────────────────────────────────┐      ┌──────────────────────────────────┐
  │ CPU caches                        │      │ Disk data pages (flushed ones)   │
  │ Buffer pool (dirty pages!)        │      │ Log file (records flushed so far)│
  │ OS page cache (unflushed writes)  │      │ Backups / archives (if configured)│
  └───────────────────────────────────┘      └──────────────────────────────────┘
              ▲                                            ▲
              └──────── updates happen HERE first ────────┘
                        flush happens LATER, maybe never before crash
```

Three consequences to say out loud:

1. A system failure loses **only what never reached disk**. A dirty page flushed five minutes ago is fine; a dirty page still sitting in RAM is gone, together with the only copy of that update — *unless the log copy of that update reached disk earlier*. That sentence *is* WAL.
2. A system failure can also produce a **torn/mixed disk state**: page A flushed, page B not yet — so the disk can hold half of a transaction. Recovery exists to fix that half-applied state, not just to "lose recent data".
3. A media failure loses the log too if it shared the disk. No log, no crash recovery — which is why §10 (backups) is not optional garnish but a separate mechanism for a separate failure class.

> ### ⚠️ Common interview trap: "system failure = all data lost"
>
> No. System failure loses **volatile** data only. Committed data that was flushed is safe, and committed data that was *not* flushed to its data page is still recoverable because its log records were flushed first. If an interviewer hears "crash means recent commits are gone", they will push: "Then how does any bank promise durability on a machine with RAM?" — and the answer is the next four sections.

### 2.2 Source-note correction (accuracy over the outline)

The crash-course source PDF (Part 16.1) labels transaction failure as "Data Lost? No (rolled back)". More precisely: the transaction's effects are *annulled*, which is not the same as "nothing was lost" if the transaction had already written dirty pages to disk before aborting (see *steal*, §6) — undo work or a no-steal policy is then required to reach the clean state. And its system-failure row ("in-memory data only") is right but incomplete without the torn-state point above: the danger is not just loss, it is *inconsistency between flushed and unflushed pages of the same transaction*.

---

## 3. Shadow Copying: Atomicity by Copy-and-Switch (LEC-13)

The simplest way to get atomicity and durability needs **no log and no undo/redo at all**: never modify the live database in place. Instead, do all the work on a copy, and only "publish" it with one atomic pointer flip at the very end. The price — copying the whole database for every transaction — is why real systems don't ship it (§3.5), but as an intuition for *what a commit point is*, nothing beats it.

### 3.1 How it works, step by step

**Assumption (LEC-13): only one transaction is active at a time.** Remember this constraint; it is the scheme's fatal limitation, §3.5.

A single on-disk pointer, the **db-pointer**, always names the current (live) copy of the database. One transaction `T` that wants to update the database then proceeds:

1. **Copy.** `T` creates a complete new copy of the database (the *new copy*). The existing copy, pointed to by db-pointer, becomes the **shadow copy** and is left completely untouched from now on.
2. **Update the copy only.** Every read/write of `T` happens against the new copy. The shadow copy still holds the entire pre-transaction state, byte for byte.
3. **Abort path:** if `T` must abort at any point, simply **delete the new copy**. The shadow copy was never touched, db-pointer never moved — zero undo work.
4. **Commit path, in this exact order:**
   a. The system ensures **all pages of the new copy are written to disk** (flushed, not just in RAM).
   b. The system atomically updates **db-pointer** to point to the new copy.
   c. The new copy is now the current database; the old (shadow) copy is deleted.
   d. `T` is **committed at the instant the updated db-pointer reaches disk** — that single write is the commit point. The client is told "done" only after it.

Two machines are at work: *copy-and-work-elsewhere* gives atomicity (the old state survives untouched until publish), and *flush-everything-then-flip-one-pointer* gives durability (the pointer never names a half-written copy).

### 3.2 Worked example: the same bank transfer, crashed at every interesting point

Start state, all on disk: **Copy-0: A = 10000, B = 5000**, `db-pointer → Copy-0`. Transaction `T1` transfers 2000 from A to B, working on Copy-1 (A = 8000, B = 7000).

| Crash point | db-pointer on disk | What restart sees | Verdict |
|---|---|---|---|
| **P1.** While copying, or mid-update, *before* step 4a finishes | → Copy-0 | Copy-0: 10000 / 5000. Copy-1 is partial garbage, ignored and deleted on cleanup | T1 never committed → **no trace**. Atomicity ✔ |
| **P2.** After *all* of Copy-1 is safely on disk, but *before* the pointer flip | → Copy-0 | Copy-0: 10000 / 5000 — even though a complete, correct Copy-1 sits on disk | Still **not committed**. "Fully written" ≠ committed; only the pointer flip commits. Old state seen ✔ |
| **P3.** *During* the db-pointer write itself | → Copy-0 **or** → Copy-1, never a torn in-between value (see §3.3) | One complete copy or the other | Whichever value the atomic sector write landed on decides committed/not — but never a mixed state ✔ |
| **P4.** After the flip, before the old copy is deleted | → Copy-1 | Copy-1: 8000 / 7000. Copy-0 is now just an orphan to clean up | T1 committed and durable: every page of Copy-1 was flushed *before* the flip, so the pointer cannot name a half-written database ✔ |
| **P5.** After Copy-0 is deleted | → Copy-1 | Copy-1: 8000 / 7000 | Normal steady state; next transaction starts by copying Copy-1 |

Walk P2 and P4 slowly in an interview — they are the two points examiners probe: P2 shows the commit point is the *pointer write*, not the completion of the data writes; P4 shows why the ordering in step 4 (pages first, pointer second) is non-negotiable. Reverse steps 4a/4b and a crash at P4-style timing leaves the pointer naming a copy whose pages never reached disk — durability destroyed by one swapped order.

### 3.3 Why the pointer must fit in one atomic unit (source correction)

LEC-13 says the scheme depends on the db-pointer write being atomic, and that disk systems provide atomic updates to "an entire block or at least a disk sector", so the pointer is stored at the beginning of a sector. Sharpen that for accuracy:

- The guarantee needed is: **the pointer is either fully old or fully new, never half-written.** A write interrupted by power loss must not leave a pointer to nowhere.
- Storage guarantees atomicity for **one sector** (historically 512 B, now often 4 KiB), *not* for an arbitrary multi-sector block. So the load-bearing detail is not "put it at the beginning" — it is **make the pointer small enough to lie entirely within a single sector**, so one atomic sector write carries the whole flip.
- If the pointer straddled a sector boundary, a crash mid-flip could leave the first half new and the second half old — a corrupted pointer to a non-existent copy. That is exactly P3's forbidden outcome, reintroduced by careless layout.

> ### ⚠️ Trap: "the shadow copy is a backup"
>
> No. The shadow copy is deleted immediately after a successful commit (step 4c) — it exists only to serve the *in-flight* transaction. It protects against system failure during that one transaction, not against disk loss, and it is never a restorable backup. Backups are §10.

### 3.4 Shadow copying vs log-based recovery

| | Shadow copying (§3) | Log-based recovery (§4–§7) |
|---|---|---|
| Where updates happen | On a full new copy; live copy untouched | In place, in the buffer pool, after logging first |
| Commit point | Atomic db-pointer flip to disk | Commit record flushed to log on stable storage |
| Abort cost | Delete the new copy — no undo | Undo from old values (§7.3) |
| Crash recovery work | Follow the pointer; nothing to replay | Scan log, redo winners, undo losers (§7–§9) |
| Concurrent transactions | **One at a time** (stated assumption) | Many, interleaved in one log |
| Cost per transaction | Copy the **entire database** | Append a few small log records |
| Media failure (disk dies) | Both copies gone — no help | Also no help; needs backups (§10) |

### 3.5 Why it is only taught, not shipped — and the page-level refinement

LEC-13's own verdict: *"Inefficient, as entire DB is copied for every transaction."* Add the concurrency point and the full indictment is: O(database size) write amplification per transaction, double the disk footprint, and serial execution only. A page-level refinement, **shadow paging**, copies only the pages a transaction modifies (copy-on-write) and flips a shadow *page table* instead of a raw file pointer — same commit-point idea, far less copying — but it still struggles with concurrency and garbage collection of old pages, so production systems go log-based (§4 onwards) and keep shadow-style copy-and-swap only for narrower jobs (snapshots, filesystem-level tricks).

---

## 4. The Log: Anatomy of a Diary Entry

### 4.1 Intuition

If the buffer pool is the desk sheet, the log is a *sequentially written diary* kept somewhere safe: "At 10:01, transaction T1 changed account A from 10000 to 8000." The diary is written **before** the sheet is allowed to leave the desk, and diary entries are small and sequential, so flushing them is cheap compared to flushing scattered data pages.

### 4.2 Record anatomy

The classic textbook record (source Part 16.2) is:

```text
[TID, Operation, Object, Old_Value, New_Value]
```

Read it as a sentence. Each field earns its place:

| Field | Meaning | Why it must be there |
|---|---|---|
| `TID` | Transaction id that made this change | Recovery must group records by transaction to decide commit/no-commit per transaction |
| `Operation` | insert / update / delete (plus special records: begin, commit, abort, checkpoint, compensation) | The same log must serve redo, undo, and analysis |
| `Object` | Which row/page/value was touched (in real systems: page id + offset, plus enough context to reapply) | "Some account changed" is useless; recovery must find *that* cell |
| `Old_Value` | Value **before** the change | The raw material for **undo**: set the cell back to this |
| `New_Value` | Value **after** the change | The raw material for **redo**: set the cell to this |

Plus, in real systems: a **Log Sequence Number (LSN)** — a monotonically increasing id/offset stamped on every record and also stamped *on the data page* when the page is modified (the page's `pageLSN` = LSN of the last log record applied to it). LSNs are what let recovery ask "is this change already on the disk page, or not?" without guessing. You will meet them again in §5 and §9.

Schematic log across one bank transfer:

```sql
-- The transaction whose log we will follow for the rest of the note:
BEGIN;
UPDATE account SET balance = balance - 2000 WHERE acc = 'A';  -- 10000 -> 8000
UPDATE account SET balance = balance + 2000 WHERE acc = 'B';  --  5000 -> 7000
COMMIT;
-- (or ROLLBACK; if something fails between the two UPDATEs)
```

```text
LSN | TID | Operation        | Object     | Old | New   | Meaning
----+-----+------------------+------------+-----+-------+-----------------------------
 5  | T1  | <T1 start>       |            |     |       | T1 began
 6  | T1  | update A.balance | A          |10000| 8000  | debit recorded (old AND new)
 7  | T1  | update B.balance | B          | 5000| 7000  | credit recorded (old AND new)
 8  | T1  | <T1 commit>      |            |     |       | T1 is now promised durable
 9  | T2  | <T2 start>       |            |     |       | T2 began
10  | T2  | update A.balance | A          | 8000| 7500  | T2's debit (never commits)
   ~ |     |        CRASH HERE (power loss)                |
```

### 4.3 Why log **both** old and new — the single most-asked follow-up

Because the two values answer two opposite questions at restart, and recovery does not know in advance which question it will need to ask for a given record:

- **Undo question:** "This transaction never committed — how do I erase it?" → needs **old**.
- **Redo question:** "This transaction committed but its page never reached disk — how do I recreate it?" → needs **new**.

Logging only the new value makes rollback impossible for a change whose page was flushed early. Logging only the old value makes it impossible to reconstruct a committed change that lived only in RAM. A system that logs both (undo/redo logging, §7) can answer either question — at the price of bigger log records. Systems that log only one are *relying on a buffer policy* to guarantee they will only ever need the other answer. That trade is §6–§7.

> **Refresher (5 lines, so this note stands alone):** rows above are logical values; physically, an `UPDATE` in PostgreSQL/MySQL-Engine-InnoDB copies the row into a buffer-pool page and edits it there. The data *file* still holds the old row until that page is flushed. So at any instant there are potentially three versions of a cell: on disk (oldest), in RAM (newest), and in the log (both). Recovery is the art of reconciling the three after the RAM copy vanishes.

---

## 5. The WAL Rule, Stated Precisely

### 5.1 The rule

> **Write-Ahead Logging rule:** For any update, the log record describing that update must be written to stable storage (flushed/`fsync`ed) **before** the data page containing the updated value is written to stable storage. And a transaction's **commit record must be flushed before the `COMMIT` is acknowledged to the client.**

Two separate guarantees hide inside that one rule:

1. **Log before data** (per update) — so that any change visible on disk can always be *undone* (its old value is safely on disk in the log), and any change lost with RAM can always be *redone* (its new value is safely on disk in the log). Once the log record is on disk, the information exists twice; the crash can destroy at most one copy of it, because the two copies are on disk in a forced order.
2. **Commit record flushed before ack** — so that "committed" *means* "recoverable", from the moment the client is told. The data pages themselves may still be dirty in RAM; they do not need to be flushed for durability, because redo will rebuild them.

Note what WAL does *not* require: it does not require the data page to be flushed at commit time. That decoupling — commit only forces a small sequential log append, not random writes to scattered pages — is the entire performance point of WAL, and it is the correct answer to §11's trap.

### 5.2 Worked timeline: crash in the middle of the transfer

Follow T1 (§4.2) with concrete disk states. `RAM page` = buffer-pool copy, `Disk page` = data file content, `Disk log` = flushed log content.

| Time | Event | RAM page A / B | Disk page A / B | Disk log | If power dies *now* |
|---|---|---|---|---|---|
| t0 | Start state, everything flushed | 10000 / 5000 | 10000 / 5000 | …LSN 4 | — |
| t1 | T1 updates A in RAM; **log LSN 6 flushed to disk first (WAL)** | 8000 / 5000 | 10000 / 5000 | …LSN 6 | Disk still says 10000/5000 — consistent old state. T1 uncommitted → nothing to undo on disk. ✔ |
| t2 | T1 updates B in RAM; log LSN 7 flushed | 8000 / 7000 | 10000 / 5000 | …LSN 7 | Same: disk is old-but-consistent. ✔ |
| t3 | Buffer manager (flush daemon) evicts dirty page containing A early — allowed *only because* LSN 6 is already on disk | 8000 / 7000 | **8000** / 5000 | …LSN 7 | Disk now shows debit without credit — **torn**. But LSN 6 + LSN 7 on disk let recovery undo A (T1 has no commit record) → back to 10000/5000. ✔ Atomicity saved by WAL. |
| t4 | T1 executes `COMMIT`; engine flushes **commit record LSN 8** to disk, *then* replies "OK" | 8000 / 7000 | 8000 / 5000 | …LSN 8 (commit) | Recovery sees commit record → T1 must survive. A already on disk ✔; B still only in RAM, now lost — but LSN 7 is on disk, so redo sets B = 7000. ✔ Durability saved by WAL. |
| t5 | T2 starts, debits A in RAM (8000 → 7500), logs LSN 10, **crashes before commit** | 7500 / 7000 | 8000 / 5000 | …LSN 10, no commit for T2 | Recovery: T2 uncommitted, its change never reached disk → no undo needed; any redo must *skip* T2. Final: 8000 / 7000. ✔ |

Step through the two danger moments and say them slowly in an interview:

- Crash at **t3** (before commit, after a page flush): the disk is *wrong* (money destroyed), but the log contains everything needed to erase T1 → **undo using old values**.
- Crash at **t4→t5 boundary** (after commit ack, before B's page flush): the disk is *incomplete*, but the log contains everything needed to rebuild → **redo using new values**.

Without WAL, t3 is unrecoverable (a flushed debit with no record of the old value) and t4 is a broken promise (client told "committed", data gone). The rule exists precisely to forbid both windows.

### 5.3 Idempotence: replaying a log record twice must be safe

Flushes and crashes make "did this page reach disk before the crash?" genuinely unanswerable in general — a write in flight during power loss may or may not have landed. Recovery therefore applies redo by setting the cell to the log's **new value** (an absolute assignment), not by re-executing "subtract 2000" (a relative operation). Applying "set A = 8000" twice yields 8000 both times; applying "A = A − 2000" twice yields 6000 and corrupts silently. Real engines refine this with page LSNs (§9): redo a record only if `record.LSN > page.pageLSN`, which skips work already on disk *and* keeps replay idempotent. Absolute-value logging is the introductory version of the same idea — mention both.

---

## 6. Buffer Policies: Steal / No-Steal, Force / No-Force

WAL tells one half of the story. The other half is *when the buffer manager is allowed to flush dirty pages*, because that decides which recovery jobs are even necessary. Two independent yes/no questions:

| Policy | Question | Meaning |
|---|---|---|
| **Steal** vs **No-Steal** | May a dirty page be flushed to disk *before* its transaction commits? | Steal = yes (frees buffer space early, but an uncommitted change can reach disk). No-Steal = no (uncommitted changes stay in RAM until commit). |
| **Force** vs **No-Force** | Must *all* dirty pages of a transaction be flushed to disk *before* committing? | Force = yes (commit waits for random data-page writes). No-Force = no (commit may return while pages are still dirty in RAM). |

### 6.1 What each combination demands from the log

| Steal? | Force? | Can an uncommitted change be on disk at crash? | Can a committed change be missing from disk at crash? | Crash recovery needs |
|---|---|---|---|---|
| No | No | No (never flushed pre-commit) | Yes | **Redo only** |
| No | Yes | No | No | **Neither** (for crash recovery)* |
| Yes | No | Yes | Yes | **Undo + Redo** |
| Yes | Yes | Yes | No | **Undo only** |

\* Nuance worth one sentence in an interview: "neither" describes *crash* recovery only. A voluntary `ROLLBACK` of a still-running transaction still needs old values in memory/log to back out — no-steal/no-force just means a *crash* automatically discards uncommitted work because it never reached disk.

How to derive the table in 10 seconds (say this, don't memorise): *steal ⇒ uncommitted data may be on disk ⇒ need undo. no-force ⇒ committed data may be absent from disk ⇒ need redo.* The two policies are independent, so the four rows fall out mechanically.

### 6.2 Why real systems all pick Steal + No-Force

Define each policy as a *restriction* and you see why nobody ships the restrictive corners:

- **No-Steal is impractical:** a long transaction touching more pages than the buffer pool holds would be impossible to run — it could never flush anything until commit, but it needs buffer space back *during* execution. Holding all its pages hostage also blocks other transactions' pages.
- **Force is slow:** committing would require writing every touched page to random disk locations before replying — many small random writes on the critical path of every transaction. No-Force lets commit flush one small sequential log tail end and reply immediately.
- **Steal + No-Force** therefore accepts that both redo and undo will be needed after a crash — and pays for that flexibility with **undo/redo logging** (§7.3), which handles both. PostgreSQL and InnoDB both live in this corner. When an interviewer asks "which logging does MySQL/PostgreSQL use?", this is the chain: *steal + no-force ⇒ undo/redo logging ⇒ ARIES-style recovery.*

---

## 7. Three Logging Schemes Compared, With a Worked Log Each

Same starting state for all three examples:

| account | balance (on disk, and in RAM) |
|---|---|
| A | 10000 |
| B | 5000 |

**Scenario:** T1 transfers 2000 A→B and commits. T2 debits A by 500 and crashes *before* committing. We ask, per scheme: what is logged, what may be on disk at the crash, and what recovery must do.

### 7.1 Undo logging — log only the old value

- **Rule:** before modifying a page in RAM, write `[TID, object, old]` to the log and flush the log before flushing that data page (log-before-data still holds). Data pages **may** be flushed any time (steal). At commit: flush **all** data pages of T1, *then* flush the commit record (force). Commit is therefore exactly as slow as Force always is — this scheme *paired with* steal+force.
- **Can reconstruct without redo:** committed ⇒ on disk already; if it's not on disk, the commit record isn't either, but the transaction hasn't been acknowledged yet… careful: the guarantee is "commit record on disk ⇒ data on disk", because pages are flushed first. ✔

| LSN | Record | Disk page A / B after |
|---|---|---|
| 6 | `[T1, A, old=10000]` flushed before RAM edit | 10000 / 5000 |
| 7 | `[T1, B, old=5000]` flushed before RAM edit | 10000 / 5000 |
| — | (page A flushed by steal **before commit** — allowed) | **8000** / 5000 |
| 8 | T1 commit: first flush page B, then flush `<T1 commit>` | 8000 / 7000 |
| 10 | `[T2, A, old=8000]`; T2 debits A in RAM, page **stolen to disk**, then crash | **7500** / 7000 |

Recovery: scan log; T1 has a commit record ⇒ trust disk, do nothing. T2 has file records but **no commit record** ⇒ undo it: set A back to old value 8000. Final: **8000 / 7000**. ✔ Only undo was needed.

**Costs:** commit latency = flush every touched page (slow, random I/O). **Benefit:** if the page was stolen early, the old value is guaranteed in the log (WAL ordering). This is the textbook scheme, rarely the shipped one.

### 7.2 Redo logging — log only the new value

- **Rule:** write `[TID, object, new]`; **no-steal** (a modified page may be flushed only after the transaction's commit record is on disk) and **no-force** (after commit, pages may linger dirty; only the log was flushed at commit).
- **Can reconstruct without undo:** uncommitted ⇒ never reached disk, so a crash erases it for free; committed ⇒ new value is in the log, redo replays it onto disk if needed.

| LSN | Record | Disk page A / B after |
|---|---|---|
| 6 | `[T1, A, new=8000]` | 10000 / 5000 |
| 7 | `[T1, B, new=7000]` | 10000 / 5000 |
| 8 | `<T1 commit>` flushed → client acked. **Pages not flushed** (no-force) | 10000 / 5000 |
| 10 | `[T2, A, new=7500]` in log/RAM only; crash before commit ⇒ page never flushed (no-steal) | 10000 / 5000 |

Recovery: redo T1's records → A=8000, B=7000; skip T2 entirely (no commit record, nothing on disk to erase). Final: **8000 / 7000**. ✔ Only redo was needed, and commit was fast (one sequential log flush).

**Costs:** no-steal blocks long transactions (see §6.2) and forbids buffer eviction of uncommitted pages; also, once pages *are* flushed after commit, you may not overwrite them with a later uncommitted transaction's values destined for disk — the restriction propagates. Rarely shipped as-is.

### 7.3 Undo/Redo logging — log both (what real systems do)

- **Rule:** log `[TID, object, old, new]` (plus LSNs); **steal + no-force**; WAL rule (§5.1) enforced per record and at commit. Commit flushes only the log tail. Every record can be undone (old) or redone (new), and recovery decides per transaction using the commit/abort records it finds.

| LSN | Record | Disk page A / B after |
|---|---|---|
| 6 | `[T1, A, 10000→8000]` (flushed before page A may flush) | 10000 / 5000 |
| 7 | `[T1, B, 5000→7000]` | 10000 / 5000 |
| — | page A stolen to disk pre-commit (allowed) | **8000** / 5000 |
| 8 | `<T1 commit>` flushed → ack. Page B still dirty in RAM only | 8000 / 5000 |
| 10 | `[T2, A, 8000→7500]`; page A (now 7500 in RAM) **stolen to disk**; crash | **7500** / 5000 |

Note the disk at crash is *doubly wrong*: B missing a committed credit, A showing an uncommitted debit. Recovery, end to end:

1. **Redo pass (repeating history):** replay new values for *all* logged updates in LSN order, committed or not: A=8000, B=7000, then A=7500. Disk temporarily: 7500 / 7000. (Redo-first matters in §9: it restores the exact crash-time disk state, including uncommitted work that was stolen, so undo then has a known starting point.)
2. **Undo pass:** T2 has no commit record → walk T2's records backwards, apply old values: A back to 8000. T1 committed → leave alone.
3. Final: **8000 / 7000** ✔ — committed transfer fully present, partial T2 fully absent.

The redo-then-undo order surprises many students ("why redo work I'm about to throw away?"). Short answer: because a stolen uncommitted page is *already* on disk in some intermediate state, and the log is the only reliable map of what the disk page contains; redo reconstructs a known state, undo then excises the losers cleanly. §9 names this *repeating history*.

### 7.4 Comparison table

| Feature | Undo logging | Redo logging | Undo/Redo logging |
|---|---|---|---|
| Log contains | old value | new value | old + new (+ LSNs) |
| Buffer policy it pairs with | steal + force | no-steal + no-force | steal + no-force |
| At commit, must flush… | all data pages, **then** commit record | commit record only | commit record only |
| Crash recovery does | undo losers | redo winners | redo everyone, then undo losers |
| Commit latency | High (random page writes) | Low (sequential log flush) | Low (sequential log flush) |
| Long transactions | OK (steal allowed) | Problematic (no-steal) | OK (steal allowed) |
| Log size | Smallest per record | Smallest per record | Largest per record |
| Used by (as-is) | Textbook schemes | Textbook schemes | PostgreSQL, InnoDB (ARIES-family algorithms) |

> **Dialect/implementation note:** "PostgreSQL uses undo/redo logging" needs one footnote — PostgreSQL famously has **no separate undo log file**; old row versions are kept *in the data pages themselves* (MVCC dead tuples) and vacuum reclaims them, while WAL records carry enough old/new information for redo and for MVCC undo-by-visibility. InnoDB keeps genuine undo records in undo tablespaces, which also serve its MVCC reads. The *algorithmic* contract (steal + no-force + WAL + both-values-available) is the same; where the old values physically live differs. Saying the contract correctly earns more marks than naming a file.

```sql
-- You can see the survival knob on a live server (PostgreSQL):
SHOW synchronous_commit;   -- 'on' (default): COMMIT waits for WAL flush to disk.
                           -- 'off': much faster, but a crash can lose recent commits.
```
```sql
-- MySQL / InnoDB equivalents:
SHOW VARIABLES LIKE 'innodb_flush_log_at_trx_commit';  -- 1 = fsync redo log at every commit (default)
SHOW VARIABLES LIKE 'sync_binlog';                     -- 1 = also fsync the binary log each commit
```
These settings *are* the WAL rule made configurable — §11 returns to them.

---

## 8. Checkpoints: Bounding the Recovery Scan

### 8.1 The problem checkpoints solve

Without checkpoints, recovery after a crash must scan the log **from the very beginning of time** — every record ever written — because some ancient committed change might still not be on its data page. Log grows unboundedly, restart time grows unboundedly, and old log can never be deleted. Checkpoints exist to draw a line: "everything before this line is already reflected on disk (or is made so), recovery may start here."

- A **checkpoint** is a log record plus a procedure: flush dirty pages to disk, flush the log, write a `<checkpoint>` record listing which transactions were active and which pages were dirty at that moment.
- Recovery then starts analysis from the **most recent completed checkpoint**, not from LSN 0. (Refinement below.)

### 8.2 Naive checkpointing — and why it hurts

The textbook-simple version: stop the world — block new updates, flush *all* dirty pages, write the checkpoint record, resume. Correct, and miserable: a burst of random writes plus a traffic jam, exactly when the checkpoint is due. Fine for a 500-line exam answer; not fine for a payments switch.

### 8.3 Fuzzy checkpointing (one paragraph, the shipped version)

A **fuzzy checkpoint** takes the snapshot *without stopping the world*: it writes a `<begin checkpoint>` record, then, while normal processing continues, records the set of active transactions and dirty pages, flushes dirty pages in the background over time, redirects their flush completions into the checkpoint_end record, and finally writes `<end checkpoint (active-txn table, dirty-page table)>`. Because flushing overlaps live traffic, the on-disk data at any instant is a *fuzzy* mixture — some pages flushed before the checkpoint, some after, some transactions started mid-checkpoint. Recovery therefore cannot blindly "start after the last checkpoint" (the source PDF's simplification): analysis **begins at the earliest still-relevant begin-checkpoint record**, merges the tables forward through the log, and uses page LSNs to decide precisely which redo records still need applying. The win is that recovery work is still bounded by recent log volume, without ever freezing the system. (PostgreSQL's checkpoints and InnoDB's fuzzy checkpointing are this idea at industrial scale; both also rate-limit their flushes so a checkpoint doesn't saturate the disk.)

> ### ⚠️ Trap: "checkpoint = backup"
>
> No. A checkpoint only forces *in-memory* state out to the *same* disk, as part of normal operation; it protects against system failure, not media failure, and it is not a restorable copy of the database. Losing the disk loses checkpoints and data together. Backups are §10.

---

## 9. ARIES in Eight Lines (High-Level Flag)

ARIES (Algorithms for Recovery and Isolation Exploiting Semantics, Mohan et al., IBM, 1992) is the algorithm family behind PostgreSQL/InnoDB-style crash recovery. You will not be asked to implement it; you will be asked "what are its phases?" — so know the phases, the two invariants, and that it is *physiological* logging (redo at page level, undo at logical level) in production systems. Deliberately high-level:

1. **Logging:** every update writes a redo+undo log record with an LSN; WAL is enforced (log flushed before page; commit record flushed before ack).
2. **PageLSN stamp:** each modification stamps the page with that record's LSN, and a dirty-page table tracks which pages are dirty and since which LSN.
3. **Analysis:** scan forward from the begin-checkpoint; rebuild the transaction table (committed / in-flight / aborted) and dirty-page table as of the crash.
4. **Redo — repeating history:** scan from the *earliest* LSN that dirtied a page; reapply records whose LSN exceeds the on-disk page's PageLSN, for committed **and** uncommitted transactions alike — restoring the exact crash-time state.
5. **Undo:** for each loser transaction, walk its records backward applying old values, **in reverse LSN order**, following compensation records (below).
6. **Compensation Log Records (CLRs):** undo itself is logged, but a CLR carries a pointer past the record it compensates — so if a crash strikes *during* recovery, the restarted recovery does not undo the same work twice. Undo becomes idempotent across crashes-of-recovery.
7. **Invariants to quote:** WAL always; redo puts back crash-time state; undo is itself logged and resumable.
8. **Why it matters commercially:** because analysis finds commit status from the log and pageLSNs make redo precise, ARIES-style recovery can also exploit *semantic* undo (e.g. "insert rollback = delete that key") — the "E" in ARIES — which is why lock-free/fast-restart variants exist under the same umbrella.

If pressed deeper, the honest interview answer is: "ARIES = analysis + repeating-history redo + CLR-based undo, all LSN-driven under WAL; PostgreSQL and InnoDB implement variants of it." That sentence, delivered calmly, beats a memorised pseudocode blob.

---

## 10. Backups & Point-in-Time Recovery: When the Disk Itself Is Gone

Crash recovery (§5–§9) assumes the disk and its log survived. **Media failure breaks that assumption** — disk dead, files deleted, corruption. The only sources of truth left are copies made *beforehand*: backups plus archived logs. This is a separate mechanism with a separate vocabulary; interviewers probe the boundary deliberately.

### 10.1 Backup types

| Type | What it copies | Restore procedure | Backup window | Restore time / storage | Classic use |
|---|---|---|---|---|---|
| **Full** | Entire database, everything | Restore the one copy | Slowest (copy everything) | Fastest restore; most storage | Weekly baseline; small DBs (nightly) |
| **Incremental** | Only what changed **since the last backup of any type** | Full, then *every* incremental in order | Fastest daily | Slowest restore (long chain); least storage | Daily on large DBs |
| **Differential** | Everything changed **since the last full** | Full + latest differential only | Grows through the week | Medium restore (chain of ≤2); medium storage | Compromise in textbook plans |

Worked week (full Sunday, daily backups Mon–Sat, disk dies Saturday 18:00):

```text
Sun: FULL ────────────────────────────── everything
Mon: changes M1        Tue: changes M2        Wed: M3   Thu: M4   Fri: M5   Sat: M6
Incremental restore: FULL + M1 + M2 + M3 + M4 + M5 + M6   (6 pieces, each must exist & be intact)
Differential restore: FULL + (M1..M6 cumulative as of Fri/Sat latest differential)  (2 pieces)
```

One broken incremental in the middle of the chain poisons everything after it — the standard objection to long incremental chains, and the reason real schedules interleave frequent fulls.

### 10.2 Point-in-Time Recovery (PITR)

A full backup restores the database to *backup time*. PITR closes the gap to *any* chosen moment by replaying **archived WAL/binlog segments** forward from the backup:

```text
[Full backup @ Sun 02:00] ──WAL archive──▶ 02:00 ──▶ ... ──▶ CRASH @ Sat 17:42
        └──────────── replay archived log ────────────┘        stop anywhere,
                                                              e.g. 17:41:59,
                                                              or just before a bad deploy @ 17:30
```

- **Mechanism:** base backup + continuous archiving of WAL (PostgreSQL: `archive_command`/`pg_basebackup --wal-method=stream`; MySQL: base backup + retained **binlogs**). Recovery = restore base, then replay archived segments up to the target time/TXID.
- **Two distinct uses:** (a) minimise data loss after media failure (recover to seconds before the crash); (b) **recover from logical damage** — a bad migration, an accidental `DELETE` without `WHERE` at 17:30 — by restoring to 17:29:59 on a side instance. Logical damage is *not* fixed by crash recovery (the log faithfully replays the mistake); PITR to before-the-mistake is the fix.
- **RPO/RTO vocabulary:** RPO (Recovery Point Objective) = how much committed data you may lose (≈ archiving interval); RTO (Recovery Time Objective) = how long restore takes (≈ backup size + replay length). Interviewers at infra-flavoured companies love asking which backup type optimises which.

> ### ⚠️ Trap: "WAL makes backups unnecessary"
>
> WAL files are designed to be **recycled** — once a checkpoint passes and pages are flushed, old WAL segments are deleted/reused. Surviving a *system* crash needs only recent WAL; surviving *disk loss* needs archived WAL and base backups shipped elsewhere. The diary is torn up once the register is written; a backup is a photocopy kept in another building. Different jobs, different failure classes.

| | Crash recovery (WAL + checkpoint) | Backup + PITR |
|---|---|---|
| Failure handled | System failure (RAM lost, disk OK) | Media failure + logical damage |
| Data source | On-disk log since last checkpoint | Base backup + archived log segments |
| Stops at | Crash moment, exact committed state | Any chosen point-in-time |
| Automatic? | Yes, on restart | No — an operational restore procedure |

---

## 11. Trap Deep-Dive: "Does COMMIT Mean the Data Is on Disk?"

This is the single highest-value nuance in the whole topic, and the source PDF's shorthand — "committed = permanently saved to disk" (Part 10) — is exactly the oversimplification an interviewer will test.

**Precise answer:** a successful `COMMIT` (under default strict settings) means the transaction's **commit record has been flushed to stable storage in the log**. The changed **data pages may still exist only in the buffer pool**. If the machine crashes one microsecond later, those pages are lost — and *it does not matter*, because redo (§7.3, §9) rebuilds them from the log on restart. Durability is a promise about the *log*, redeemed via recovery, not a promise that data pages have reached their home files.

```text
Client                DBMS
  │  COMMIT ──────────▶ │
  │                     │  append <T commit> to WAL
  │                     │  fsync WAL ──▶ now T is durable (in the log)
  │  ◀──── "OK" ────────│      data pages: still DIRTY in RAM, flushed later
  │                     │  (background flusher writes pages whenever convenient)
        ╳ POWER LOSS ╳  │  RAM dirty pages gone; WAL on disk intact
  restart: redo replays <T commit> + its updates ──▶ data pages rebuilt ✔
```

Three refinements that separate a memorised answer from an understood one:

1. **The promise is only as strong as the flush settings.** PostgreSQL `synchronous_commit = on` (default) fsyncs WAL at commit. Setting it `off` lets commits return before the flush — a crash can then lose *acknowledged* commits (bounded window: roughly the last flush interval, often ~seconds of transactions). MySQL's `innodb_flush_log_at_trx_commit=1` is the same knob (§7.4); `2` relaxes to OS-cache flush, `0` allows ~1s loss. These are legitimate production trade-offs for throughput — with eyes open about the RPO.
2. **fsync is a contract with the disk's honesty.** "Flushed to stable storage" ultimately means the storage device acknowledges it will retain the data across power loss (write-cache flush / FUA semantics). Consumer disks with volatile write caches that lie about flush completion have historically broken this assumption — one reason databases open files with options like `O_DSYNC` and test at power-fail. You need one clause on this, not a lecture: *"durability assumes the disk honours fsync; the DBMS verifies what it can and the rest is hardware trust."*
3. **Group commit** is how systems afford fsync-per-commit: many concurrent transactions' commit records are flushed in one disk sync, so the latency is amortised across all of them. If asked "but fsync per transaction would be unusable?", group commit is the answer.

---

## 12. Mistakes Students Make, and How the Interviewer Probes Deeper

### 12.1 The five classic mistakes

1. **"COMMIT writes data to disk."** Corrected in §11: commit flushes the *log*; data pages (no-force) may follow whenever. Bonus trap in reverse: under force-based undo logging commit *does* flush pages — so answer with the policy, not a slogan.
2. **"Undo logging logs the new value / redo logging logs the old."** Swap-check: *undo needs old, redo needs new*; the scheme is named after what recovery *does*, which is the opposite value from what the other scheme does. Say the sentence from §4.3 and the pair locks in.
3. **"Redo only replays committed transactions."** In ARIES-style undo/redo, redo replays *everyone* (repeating history, §7.3/§9) and undo then removes the losers. Redo-only logging (no-steal) is the scheme where redo-only-committed happens to be true — because uncommitted work provably never touched disk.
4. **"A checkpoint means recovery scans nothing / starts after the checkpoint."** Fuzzy checkpoints (§8.3) force recovery to start from a *begin*-checkpoint and merge tables forward; the bound is on *how far back*, not "zero work after the line".
5. **"WAL/backup/checkpoint are interchangeable safety nets."** §8.3 and §10.2: checkpoint = flush-to-same-disk timing marker; WAL = crash-recovery diary on disk; backup = copy surviving disk loss. Naming which failure each covers is the whole game.

### 12.2 The follow-up chain (what "tell me about WAL" usually becomes)

```text
"Explain WAL."
└─▶ "So is the data on disk after COMMIT?"
    └─▶ "Then what does fsync actually flush — and what setting controls it?"
        └─▶ "Why not just flush the data pages at commit?"
            └─▶ "Your page was flushed before commit and the txn crashed — now what?"
                └─▶ "Why log BOTH old and new? Can't redo just re-run the UPDATE?"
                    └─▶ "Recovery scans the log from the beginning of time?"
                        └─▶ "And if recovery itself crashes halfway through undo?"
                            └─▶ "Disk dies. Log's gone too. Now what?"
```

Suggested one-line answers to carry into that chain: commit=no-force log flush (§11) → `fsync`/group commit (§11) → because steal+no-force is the only scalable corner (§6.2) → undo from the old value, guaranteed present by WAL ordering (§5.2 t3) → both values because undo and redo ask opposite questions, and absolute assignment keeps replay idempotent (§4.3, §5.3) → checkpoints bound the scan, fuzzy to avoid stopping the world (§8) → CLRs make undo resumable (§9) → backups + PITR (§10).

---

## Interview Q&A

**Q1. What is Write-Ahead Logging, in two sentences?**
WAL is the rule that a change's log record must reach stable storage before the changed data page may, and before commit is acknowledged. That ordering guarantees any on-disk change can be undone and any committed change can be redone after a crash, so commit can be fast (log flush only) while durability still holds.

**Q2. Why does a log record store both the old and the new value?**
Old values power undo of uncommitted transactions; new values power redo of committed ones whose pages never reached disk. Logging both lets a steal + no-force buffer manager work — real systems pay the larger record to get flexible flushing and fast commits.
*Go deeper: redo applies absolute new values, making replay idempotent (§5.3).*

**Q3. A transaction committed, then the server lost power before flushing its pages. Is the data lost?**
No — that is WAL's home case. The commit record and update records were fsynced to the log before the client was acked, so restart redo replays them onto the data pages and the transaction reappears exactly as committed.
*Go deeper: caveat `synchronous_commit=off` / `innodb_flush_log_at_trx_commit=0`, where acknowledged commits genuinely can be lost (§11).*

**Q4. What are steal and force, and which combination do PostgreSQL/MySQL use? Why?**
Steal = may flush a dirty page before its transaction commits; force = must flush all of a transaction's pages before commit. Production systems use steal + no-force: no-steal would strangle long transactions, force would make every commit wait on random page writes, and the cost of steal+no-force — needing both undo and redo — is handled by undo/redo logging under WAL.
*Go deeper: the 2×2 derivation "steal ⇒ undo, no-force ⇒ redo" (§6.1).*

**Q5. Distinguish undo logging from redo logging.**
Undo logging records only old values, may steal pages, but must force all pages to disk before writing the commit record; recovery only undoes losers. Redo logging records only new values, forbids steal, and its commit flushes only the log; recovery only redoes winners. Both are textbook schemes — shipped systems combine them as undo/redo logging.
*Go deeper: commit-latency and long-transaction consequences of each (§7.4).*

**Q6. What is a checkpoint, and what is fuzzy checkpointing?**
A checkpoint flushes dirty pages and records active transactions and dirty pages in the log, so recovery can start scanning from there instead of from the beginning of the log. Fuzzy checkpointing captures that snapshot without stopping the world — begin record, collect tables while traffic flows, flush in background, end record — accepting a mixed on-disk state that LSNs let recovery reconcile.
*Go deeper: recovery starts at a begin-checkpoint and merges transaction/dirty-page tables forward (§8.3).*

**Q7. What is ARIES? (60-second version.)**
An IBM recovery algorithm family built on WAL with LSNs: analysis rebuilds transaction and dirty-page tables from the last checkpoint, redo repeats history using page LSN comparison, and undo walks losers backwards writing compensation records so a crash during recovery doesn't re-undo completed work. PostgreSQL and InnoDB implement variants of it.
*Go deeper: CLRs and physiological logging (§9).*

**Q8. The disk died — WAL and data together. What now? How is that different from crash recovery?**
Crash recovery is impossible without the log, so you restore the latest base/full backup and replay archived WAL/binlog segments to the desired point — Point-in-Time Recovery — which can also roll a *logical* mistake (bad deploy, accidental DELETE) back to just before it happened. Crash recovery handles system failure automatically on restart; backup restore handles media failure and logical damage as an operational procedure.
*Go deeper: full/incremental/differential restore chains, RPO vs RTO (§10).*

---

## Self-check (cover and recall)

- [ ] I can state the WAL rule precisely — both halves (log-before-page, commit-record-before-ack) — and walk the t3/t4 crash timeline from §5.2 without looking.
- [ ] I can explain, in one breath each, what transaction / system / media failure loses, and which mechanism covers each.
- [ ] I can justify old **and** new values in a log record, and why redo uses absolute assignment (idempotence).
- [ ] I can derive the steal/force 2×2 table from scratch ("steal ⇒ undo, no-force ⇒ redo") and say why real systems pick steal + no-force.
- [ ] I can step through the §7.3 log (LSNs 6–10) and narrate redo-then-undo to the final 8000/7000.
- [ ] I can compare undo / redo / undo-redo logging on: log contents, commit-time flush, recovery action, commit latency.
- [ ] I can explain what a checkpoint bounds, why naive checkpointing hurts, and one sentence on fuzzy checkpointing + why recovery starts at a *begin*-checkpoint.
- [ ] I can give ARIES in ≤60 seconds: analysis, repeating-history redo, CLR-based undo — and flag it as high-level.
- [ ] I can distinguish full / incremental / differential backups by restore steps, and sketch PITR (base backup + archived log replay to a chosen time).
- [ ] I can answer "COMMIT = data on disk?" with the log-flush nuance, name the settings (`synchronous_commit`, `innodb_flush_log_at_trx_commit`), and mention group commit.
- [ ] I can recite the §12.2 follow-up chain with a one-line answer per rung.
