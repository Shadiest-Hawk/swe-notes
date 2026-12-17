# 02. Transactions & ACID

> Based on LEC-12 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) and Part 10 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf)
>
> **Interview TL;DR:** A transaction is an all-or-nothing unit of work — either every
> statement commits or none of its effects survive. ACID asks the database to guarantee
> **A**tomicity (no half-done work), **C**onsistency (you move from one valid state to
> another, constraints intact), **I**solation (concurrent transactions don't trip over
> each other), and **D**urability (committed work survives a crash). Isolation is a
> dial, not a switch: Read Committed (PostgreSQL's default) only stops dirty reads,
> Repeatable Read (MySQL/InnoDB's default) gives you a stable snapshot, and
> Serializable may abort you and make you retry. Pick the weakest level that is still
> correct for your invariant, and always be ready to retry on serialization failures.

---

## 1. What a Transaction Actually Is

### Intuition first

Think of a transaction like a bank clerk's adjustment slip. The clerk writes down
"move ₹5,000 from A to B" on one slip. Until the slip is stamped and filed, nobody
else sees the half-written entries, and if anything goes wrong you can tear the slip
up and nothing has changed. The stamp (`COMMIT`) is the moment the change becomes
real and permanent. A transaction is that slip, enforced by the database engine.

### Precise definition

> A **transaction** is a sequence of one or more read/write operations treated by the
> system as a single logical unit: they execute and become visible atomically, or
> they are all aborted and leave no trace.

In the LEC-12 phrasing: a transaction is *a unit of work done against the DB in a
logical sequence*, containing one or more SQL statements — the result of **all**
of them either completes successfully (every change becomes permanent) or, if any
failure happens at any point, the whole thing is rolled back (every change is
undone). Two words carry the definition: **sequence** (the statements run in a
meaningful order — debit before credit, checks before writes, §2) and **logical
unit** (the engine, not the application, decides the all-or-nothing boundary).

**Autocommit intuition (why you have met transactions already):** By default most
clients run in *autocommit* mode — every single statement is its own one-statement
transaction. `UPDATE ...;` commits immediately. That works fine until your business
operation needs *two or more* statements to stay consistent together (debit **and**
credit). Then you must group them explicitly.

```sql
BEGIN;               -- or START TRANSACTION in MySQL
  UPDATE account SET balance = balance - 5000 WHERE account_id = 'A';
  UPDATE account SET balance = balance + 5000 WHERE account_id = 'B';
COMMIT;              -- both effects become permanent, together
-- ROLLBACK;         -- both effects are undone, together
```

Two facts to internalise:

1. Until `COMMIT`, other transactions generally cannot see your changes (level
   permitting — §5). You are working on a private scratch copy.
2. `COMMIT`/`ROLLBACK` is a *decision point*, not a suggestion. After commit there
   is no "undo" — you would need a compensating transaction (a new transaction that
   reverses the business effect).

> **5-line refresher (from earlier SQL notes):** `BEGIN` starts a transaction,
> `COMMIT` makes its changes permanent, `ROLLBACK` discards them, `SAVEPOINT`
> marks a partial-recovery point inside one (§7). DDL behaves differently per
> engine — PostgreSQL wraps most DDL in transactions, MySQL implicitly commits
> around many DDL statements. Don't rely on rolling back a `DROP TABLE` in MySQL.

### Transaction states

```text
                    BEGIN
                      |
                      v
                   ACTIVE  <-----------------+
                      |                      |  (errors may be fixed with
                      |                      |   SAVEPOINT rollback, §7)
              +-------+--------+
              |                |
        all ok |                | error / abort requested
              v                v
     PARTIALLY COMMITTED     FAILED
              |                |
        COMMIT|                | rollback completes
              v                v
          COMMITTED         ABORTED
              |                |
              +-------+--------+
                      v
                  TERMINATED
```

State by state (LEC-12):

- **Active** — the first state; all read/write operations are being performed.
  Error-free execution moves it to Partially Committed; any error → Failed.
- **Partially Committed** — the transaction has executed; its changes wait in
  the buffer/in progress of being made permanent. If commit succeeds →
  Committed; if anything fails in this window → Failed. This is the dangerous
  window: a crash here must be resolved by recovery, not by the application.
- **Committed** — updates are made permanent; a new consistent state is
  achieved. **Rollback is impossible from here** — undoing means a compensating
  transaction (§1, fact 2).
- **Failed** — a failure during execution makes it impossible to continue.
- **Aborted** — on reaching Failed, all buffered changes are reversed, the
  transaction rolls back completely, and the DB's prior-to-transaction state is
  restored.
- **Terminated** — the umbrella end state: a transaction has terminated if it
  has **either committed or aborted**. Interviewers ask this as a one-liner —
  "what is the terminated state?" Answer: committed ∪ aborted, nothing pending.

> **Common interview trap — "committed means written to the data file":**
> No. Committed means the decision is recorded in the **write-ahead log** and will
> be replayed after a crash. The actual table pages may be written lazily, much
> later (this is what makes fast commits possible).

---

## 2. The Bank Transfer, Stepped Through a Crash

Account `A` = ₹10,000, account `B` = ₹3,000. Transfer ₹5,000 A → B.

### 2.1 Without a transaction (two autocommit statements)

| Step | Event | A | B | Total |
|---|---|---|---|---|
| 0 | Initial state | 10,000 | 3,000 | 13,000 |
| 1 | `UPDATE A -= 5000` **commits instantly** (autocommit) | 5,000 | 3,000 | 8,000 |
| 2 | 💥 Power loss / server crash | 5,000 | 3,000 | 8,000 |
| 3 | Restart — nobody retries the credit | 5,000 | 3,000 | **8,000** |

₹5,000 has vanished. The database did exactly what each statement asked — the
*business operation* was never atomic, because nobody told the engine it was one
unit. This is the problem transactions exist to solve.

### 2.2 With a transaction — crash between the UPDATEs

```sql
BEGIN;
  UPDATE account SET balance = balance - 5000 WHERE account_id = 'A';  -- stmt 1 DONE
  -- 💥 CRASH HERE
  UPDATE account SET balance = balance + 5000 WHERE account_id = 'B';  -- never runs
COMMIT;
```

| Step | What happens inside the engine | A (on disk) | B (on disk) | A+B seen by others |
|---|---|---|---|---|
| 0 | `BEGIN` — transaction T starts, gets an ID | 10,000 | 3,000 | 10,000 / 3,000 |
| 1 | Stmt 1 runs. **Before-image logged** (WAL: "A was 10,000, now 5,000, txn T") | 10,000* | 3,000 | 10,000 / 3,000 |
| 2 | 💥 Crash. Stmt 2 never executes. | 10,000* | 3,000 | — |
| 3 | Restart + **recovery**: log shows T started but never committed → **undo** T using before-images | 10,000 | 3,000 | 10,000 / 3,000 |
| 4 | Application retries the whole transfer; commits | 5,000 | 8,000 | 5,000 / 8,000 |

\* The page for A may even have reached disk before the crash — doesn't matter.
Recovery undoes uncommitted work from the log regardless. Onlookers never saw
"5,000 / 3,000" because stmt 1's effect was private to T until commit.

### 2.3 Crash *after* COMMIT but before pages flush to disk

Now the interesting mirror case: both UPDATEs ran, `COMMIT` returned success, then
💥 before the data pages were written.

| Step | Event | Result after restart |
|---|---|---|
| 1 | Commit record appended to WAL and **fsynced** (§3.4) | Log now says "T committed: A→5,000, B→8,000 (after-images)" |
| 2 | 💥 Crash; data pages on disk still say 10,000 / 3,000 | |
| 3 | Recovery **redoes** T from the log's after-images | 5,000 / 8,000 ✅ |

**The one-sentence version to say in an interview:** *the log decides everything —
uncommitted transactions are undone on recovery, committed ones are redone, whether
or not their pages ever reached disk.*

---

## 3. ACID, Letter by Letter: Mechanism + What Breaks Without It

Interviewers rarely want recited definitions — they want "how does the engine
enforce that, and what happens if it didn't?" Here is each letter that way.

LEC-12's framing, kept as the spine underneath: *to ensure integrity of the
data, the DB system must maintain four properties* — Atomicity (either all
operations are reflected properly, or none are), Consistency (integrity
constraints maintained before and after; the DB is consistent after the
transaction), Isolation (quoted precisely in §3.3), and Durability (after a
successful completion, changes persist even through system failures).

### 3.1 A — Atomicity: all or nothing

- **Definition:** A transaction's operations succeed together or are all rolled back.
- **Mechanism:** Undo logging. Before a page is modified, the **before-image** (old
  value) is written to the WAL. `ROLLBACK` (or crash recovery) replays before-images
  in reverse to restore the pre-transaction state. In PostgreSQL the equivalent is
  MVCC version chains: the old row version simply becomes visible again once the
  transaction is marked aborted.
- **What breaks without it:** §2.1 — money destroyed/created by half-finished work,
  orders with line items but no header, a discount applied but the order never placed.

### 3.2 C — Consistency: valid state → valid state

- **Definition:** A transaction takes the database from one state satisfying all
  declared invariants to another such state. E.g. `balance >= 0`, every order's
  `customer_id` exists, total money conserved.
- **Mechanism:** Constraints — `PRIMARY KEY`, `UNIQUE`, `CHECK`, `FOREIGN KEY`,
  `NOT NULL` — checked by the engine at statement/commit time, plus triggers and
  application logic for invariants the engine can't express. If a statement would
  violate a constraint, it fails and (in PostgreSQL) the whole transaction is
  poisoned until rollback.
- **Important limit:** The engine can only enforce invariants you *declared*. If
  "an account cannot go negative" is not a `CHECK (balance >= 0)`, ACID-C will not
  save you — a buggy `UPDATE` will happily commit a negative balance. Consistency
  is shared responsibility: schema + application code.
- **What breaks without it:** Silent invariant violation — two users both pass the
  "seat available?" check and both book seat 14A (see §5.4 write-skew discussion).

> **⚠️ Common interview trap — "Consistency" here ≠ CAP-theorem Consistency.**
> ACID's C means *the database's internal invariants hold* (a single-node property,
> about constraints). CAP's C means *every read sees the latest write across all
> replicas* (a distributed-systems property, about linearizability). Same word,
> different universe. If asked about CAP after ACID, say exactly this — it is the
> single most reliable way to sound like you understand both.

### 3.3 I — Isolation: transactions don't see each other's mess

- **Definition:** Concurrent transactions behave as if each ran alone (serially),
  even though they interleave. You choose *how strongly* via isolation levels (§5).
  LEC-12 states it pairwise: for every pair of transactions Tᵢ and Tⱼ, it appears
  to Tᵢ that either Tⱼ finished before Tᵢ started, or Tⱼ started after Tᵢ
  finished — each transaction is *unaware of other transactions executing
  concurrently*, and multiple transactions proceed in isolation, without
  interfering with each other. That "appears serial, is unaware" wording is the
  interview-ready form of the I; §5 then relaxes it level by level.
- **Mechanisms (two families):**
  - **Locking:** Row/table locks (shared for reads, exclusive for writes) under
    two-phase locking — the classic approach (detailed in the concurrency-control
    note). Readers/writers wait or block each other.
  - **MVCC (Multi-Version Concurrency Control):** PostgreSQL and InnoDB keep
    multiple row versions. Readers see a *snapshot* of committed versions as of a
    point in time and (usually) don't block writers; writers block writers on the
    same row. This is why a long report query doesn't stop the whole shop.
- **What breaks without it:** The four anomalies in §4 — dirty reads, changing
  values mid-transaction, phantom rows, lost updates.

### 3.4 D — Durability: committed means forever (across crashes)

- **Definition:** Once `COMMIT` returns success, the effects survive power loss,
  OS crash, and process kill.
- **Mechanism — Write-Ahead Logging (WAL):** The rule is *log first, page later*.
  Every change's log record (with before/after images) is appended to the WAL on
  disk and **fsynced before COMMIT acknowledges**. On recovery: redo committed,
  undo uncommitted (§2.3). Checkpoints periodically flush pages so recovery doesn't
  replay the log from the beginning of time.
- **Nuance worth saying:** Durability is a *disk/barrier* guarantee, not magic.
  PostgreSQL's `synchronous_commit = off` or MySQL's
  `innodb_flush_log_at_trx_commit = 2` deliberately weaken it (faster commits, up
  to ~1s of committed work can be lost on OS crash) — a legitimate trade for
  high-throughput non-critical writes, and a great "go deeper" line. Media failure
  (dead disk) is **not** covered by D — that's backups/replication.

### 3.5 ACID at a glance

| Letter | Promise | Main mechanism | Broken symptom |
|---|---|---|---|
| **A**tomicity | All-or-nothing execution | Undo log / aborted version chain | ₹5,000 deducted, never credited |
| **C**onsistency | Invariants hold before & after | Constraints (`CHECK`, FK, `UNIQUE`) + app logic | Negative balance, orphan rows commit fine |
| **I**solation | As-if-serial behaviour | Locks (2PL) or MVCC snapshots | Dirty reads, phantoms, lost updates (§4) |
| **D**urability | Committed survives crash | WAL + fsync before commit ack | "Committed" transfer gone after restart |

---

## 4. The Four Concurrency Problems (with Interleavings)

Setup for T1/T2 below: `account(A) = 1000`, or `product(stock) = 10`, as noted.
Read each table top-to-bottom as wall-clock time. **Values shown are what that
transaction *sees*.**

### 4.1 Dirty Read — seeing uncommitted data that may vanish

T2's report acts on a bonus payment that T1 is about to roll back.

| Step | T1 | T2 | A (private vs committed view) |
|---|---|---|---|
| 1 | `UPDATE account SET balance = 5000` (uncommitted) | | T1 sees 5,000 · others still 1,000 |
| 2 | | `SELECT balance` → **5,000** 💥 reads T1's scratch copy | |
| 3 | `ROLLBACK` — the 5,000 never really existed | | committed A = 1,000 again |
| 4 | | T2 already sent a loan email based on 5,000 | **Acted on phantom data** |

Root cause: no isolation at all. Fix: any level ≥ Read Committed.

### 4.2 Non-Repeatable Read — same row, different value, one transaction

T1 is doing a two-step approval: read balance, later re-read to confirm before paying.

| Step | T1 | T2 | Value T1 sees |
|---|---|---|---|
| 1 | `SELECT balance FROM account` → **1,000** | | 1,000 |
| 2 | | `UPDATE ... SET balance = 200` + `COMMIT` | (T1 unaware) |
| 3 | `SELECT balance` again → **200** 💥 changed under its feet | | 200 |

T1's own two reads disagree — any decision combining them ("balance was 1,000
when I checked, so the payout is safe") is unsound. Fix: Repeatable Read (snapshot)
or Serializable. **Note:** a *single-statement* `UPDATE balance = balance - x` at
Read Committed is still safe — the engine locks the row for the duration. The danger
is read-then-write in separate statements (see lost update).

### 4.3 Phantom Read — rows appearing/disappearing from a repeated query

`orders` has 2 rows for customer C with `status='PENDING'`. T1 counts them to
decide a shipment batch.

| Step | T1 | T2 | Rows matching `status='PENDING'` seen by T1 |
|---|---|---|---|
| 1 | `SELECT COUNT(*) ... WHERE status='PENDING'` → **2** | | {o1, o2} |
| 2 | | `INSERT INTO orders ... 'PENDING'` + `COMMIT` | |
| 3 | Re-runs the count → **3** 💥 a "phantom" row appeared | | {o1, o2, **o3**} |

No existing row changed — the *set* changed. This is harder to prevent than 4.2
because there is no single row to lock; you must lock a *range/predicate* (§6).
Fix (textbook): Serializable. Real engines differ — §6.2.

### 4.4 Lost Update — two writers, one silently overwrites the other

`product(stock) = 10`. Two customers buy 1 and 7 units concurrently, using
application-level read-modify-write:

| Step | T1 (buy 1) | T2 (buy 7) | stock (committed) |
|---|---|---|---|
| 1 | `SELECT stock` → **10** (app computes 10−1=9) | | 10 |
| 2 | | `SELECT stock` → **10** (app computes 10−7=3) | 10 |
| 3 | `UPDATE stock SET = 9` + `COMMIT` | | 9 |
| 4 | | `UPDATE stock SET = 3` + `COMMIT` 💥 overwrites blindly | **3** (should be 2) |

8 units were sold; stock dropped by 7. One update is *lost* — no error anywhere.
Fixes, cheapest first:

```sql
-- (a) Atomic single statement — no gap between read and write (works even at Read Committed)
UPDATE product SET stock = stock - 7 WHERE product_id = 1 AND stock >= 7;  -- rowcount 0 => reject

-- (b) Explicit lock on the read
BEGIN;
SELECT stock FROM product WHERE product_id = 1 FOR UPDATE;  -- X-lock until commit
...
COMMIT;

-- (c) Optimistic check: version column
UPDATE product SET stock = stock - 7, version = version + 1
WHERE product_id = 1 AND version = :seen_version;  -- 0 rows => someone else won, retry
```

### 4.5 Summary of the four

| Problem | One-line symptom | Classic fix |
|---|---|---|
| Dirty read | Reads another txn's uncommitted, later-rolled-back data | ≥ Read Committed |
| Non-repeatable read | Same row re-read gives a new value | Repeatable Read snapshot |
| Phantom read | Repeated predicate query gains/loses rows | Serializable / range locks / snapshot |
| Lost update | Concurrent read-modify-write clobbers a commit | Atomic `UPDATE … = col − x`, `SELECT … FOR UPDATE`, or optimistic versioning |

---

## 5. Isolation Levels

### 5.1 The four levels (SQL standard ladder)

Strongest at the bottom. Each level prevents everything above it *in the textbook
ANSI model* — real engines bend this table, see §6.

| Level | Dirty | Non-repeatable | Phantom | Lost update\* | Cost |
|---|---|---|---|---|---|
| Read Uncommitted | ❌ possible | ❌ | ❌ | ❌ | Fastest; almost never right for writes |
| Read Committed | ✅ prevented | ❌ possible | ❌ | ✅\*/❌ | Low; short locks / fresh snapshot per statement |
| Repeatable Read | ✅ | ✅ prevented | ❌ (textbook) | ✅ | Medium; throughput drops, aborts possible |
| Serializable | ✅ | ✅ | ✅ prevented | ✅ | Highest; aborts + retries expected |

\* Lost update depends on *how you write*: a single atomic
`UPDATE t SET bal = bal - x` cannot lose an update at Read Committed because the
row lock + re-evaluation is atomic. A `SELECT` → compute in app → absolute-value
`UPDATE` loses updates at *any* level below Serializable (and can still misbehave
at Repeatable Read in snapshot-mode engines without row locks — §6.1).

### 5.2 Setting the level

```sql
-- PostgreSQL: per-transaction
BEGIN TRANSACTION ISOLATION LEVEL READ COMMITTED;   -- or REPEATABLE READ / SERIALIZABLE
-- PostgreSQL: session default
SET SESSION CHARACTERISTICS AS TRANSACTION ISOLATION LEVEL SERIALIZABLE;

-- MySQL: per-transaction / global
SET TRANSACTION ISOLATION LEVEL REPEATABLE READ;
SET SESSION TRANSACTION ISOLATION LEVEL READ COMMITTED;
```

### 5.3 Defaults — know these cold (verified)

| Engine | Default | Implication |
|---|---|---|
| **PostgreSQL** | **Read Committed** | Fresh snapshot per *statement*; non-repeatable & phantom reads possible across statements |
| **MySQL / InnoDB** | **Repeatable Read** | One snapshot per *transaction*; stable reads, gap locks on range scans (§6.2) |
| Oracle | Read Committed | Snapshot per statement (like PG) |
| SQL Server | Read Committed | Locking-based by default; snapshot modes are opt-in |

> **Interview trap:** "What is *the* isolation level?" has no answer without naming
> the engine. PostgreSQL and MySQL/InnoDB — the two defaults you'll be asked about
> — differ. Say both defaults and *why* (PG trusts the app + retry; InnoDB's
> locking+MVCC hybrid can cheaply offer RR).

### 5.4 How an interviewer probes deeper (follow-up chain)

Expect this staircase; each answer should buy you the next question:

1. *"Define ACID."* → §3 one-liners.
2. *"How does durability actually work?"* → WAL + fsync before ack (§3.4), redo on recovery.
3. *"Two users read stock=10, both buy — walk me through it."* → lost-update table (§4.4) + fix (a).
4. *"So just use Serializable everywhere?"* → No — cost, aborts, retries; use the weakest correct level (§8). This is where you mention PostgreSQL Serializable can fail with SQLSTATE `40001` and the *application must retry the whole transaction*.
5. *"Does Repeatable Read stop phantom reads?"* → "Textbook: no. PostgreSQL: snapshots hide phantoms but allow write-skew. MySQL/InnoDB: gap locks prevent most phantoms on locking/range reads." (§6.2 — this nuance is the differentiator.)
6. *"What is write skew?"* → §6.3 doctors example. If you can explain this unprompted, you're ahead of most interns.

---

## 6. What Real Engines Actually Do (Beyond the Textbook Table)

### 6.1 PostgreSQL: snapshots, not lock-everything

- **Read Committed:** each *statement* gets a fresh snapshot of committed data.
  Concurrent updates to a row you `UPDATE` → you block, then re-evaluate your
  `WHERE` on the newest committed version (EvalPlanQual). Naturally atomic
  single-statement writes; read-modify-write-in-app still loses updates — use §4.4 fixes.
- **Repeatable Read (= snapshot isolation):** one snapshot for the whole transaction;
  you re-read your own snapshot forever. No dirty/non-repeatable/phantom *visible*
  anomalies — but **write skew** is allowed (§6.3) because two transactions can each
  read a consistent snapshot and write disjoint rows. If your `UPDATE` targets a row
  changed since your snapshot, PG aborts you with `40001` ("could not serialize…")
  — retry the transaction.
- **Serializable (= SSI, see §6.3):** snapshot isolation **plus** monitoring of
  read-write conflicts; dangerous interleavings abort one transaction (`40001`).
  Correct, retry required, often surprisingly usable in practice.

### 6.2 "Does Repeatable Read stop phantoms everywhere?" — No. It depends.

| Engine @ Repeatable Read | Phantom behaviour | Why |
|---|---|---|
| Textbook ANSI definition | Phantoms **possible** | ANSI only promises row-value stability |
| PostgreSQL (snapshot isolation) | Phantoms **not visible** inside your snapshot — but inserts by others are invisible to your reads, and write-skew remains | You never leave your snapshot; writes to rows you didn't touch commit freely |
| MySQL/InnoDB | Phantoms **largely prevented** for the queries that matter | Consistent reads use the txn snapshot; *locking* reads and writes take **next-key (gap) locks** on index ranges, so another txn's insert into your searched range blocks until you finish |

So the honest interview answer: *"ANSI says phantoms survive RR; in practice
PostgreSQL hides them via snapshot but permits write-skew, while InnoDB's gap locks
block the insert itself. Only Serializable (PG-SSI / InnoDB locking) is defined to
prevent the whole class."* Also note MySQL's **Read Uncommitted is rarely useful**,
and Oracle has no Serializable-with-blocking-reads equivalent worth naming here.

### 6.3 Serializable anomalies & SSI (one paragraph each)

**Write skew** — the anomaly Serializable exists to kill and snapshot isolation
misses. Two doctors on call; rule: at least one doctor must stay on call.
Both read `on_call_count = 2` concurrently, each deciding "2 > 1, I can go off
call", each updates only *their own row* — no lock conflict, both commit →
`on_call_count = 0`, invariant violated. No dirty read, no non-repeatable read, no
lost update — yet the result is equivalent to *no* serial order. (PostgreSQL RR
allows this; only Serializable — here or via `SELECT … FOR UPDATE` on a shared
guard row — prevents it.)

**SSI (Serializable Snapshot Isolation, PostgreSQL ≥ 9.1):** keeps MVCC snapshots
and their speed, but tracks read-write antidependencies between transactions —
"you read a version that a concurrent txn has since replaced" pivots. When a
pattern that could produce a non-serializable cycle forms, SSI aborts one
transaction (typically the one that would complete the dangerous structure) with
`40001`; the app retries and almost always succeeds cleanly. False positives exist
(slightly more aborts than strictly necessary) but are rare; this is why PG
Serializable is viable advice for invariant-critical short transactions, unlike
pure locking Serializable which can crawl under load. MySQL has no SSI —
Serializable there means heavy shared locking on reads, which is why it is rarely
used in InnoDB shops beyond tiny critical sections.

---

## 7. Savepoints: Partial Rollback Inside a Transaction

A savepoint marks a point you can roll back *to* without discarding the whole
transaction — essential when one optional step (e.g. apply a promo code) may fail
but the main flow (place the order) should continue.

```sql
BEGIN;
  UPDATE wallet SET balance = balance - 499 WHERE user_id = 7;      -- main effect
  SAVEPOINT after_debit;
    UPDATE promo SET used = used + 1 WHERE code = 'FESTIVE20';      -- optional effect, may fail
  -- if the promo step errors (app decides it is non-fatal):
  ROLLBACK TO SAVEPOINT after_debit;   -- undoes ONLY the promo update
COMMIT;                                 -- wallet debit still commits
```

Rules that trip people up:

- `ROLLBACK TO SAVEPOINT` destroys savepoints created *after* it, keeps earlier ones.
- Releasing/commit semantics vary slightly: in PostgreSQL, releasing a savepoint
  merges it but the work still commits/rolls back with the outer transaction;
  a savepoint is **not** a partial commit — nothing is durable until outer `COMMIT`.
- In PostgreSQL, after an error inside a transaction the transaction is in
  *aborted state* — every subsequent statement fails until you `ROLLBACK TO`
  a savepoint (or full `ROLLBACK`). This is exactly the pattern savepoints are for.
- Don't use savepoints for business compensation across services — that's the
  saga/outbox world; savepoints are intra-database only.

---

## 8. Choosing a Level in Practice

A generic worked setting: a billing service debiting an account's credit
balance — thousands of concurrent requests debiting the same wallet row.

| Situation | Sensible choice | Why |
|---|---|---|
| Single-statement debits/credits (`UPDATE bal = bal − x WHERE bal >= x`) | Read Committed (PG default) | Row lock makes each update atomic; `WHERE` guard prevents overdraft; check affected-rows |
| Report reads alongside OLTP writes | Read Committed, or a repeatable-read *read-only* txn | Consistent report numbers without blocking writers (MVCC) |
| Read-modify-write on one row across statements | Read Committed + `SELECT … FOR UPDATE`, or optimistic `version` column | Lock/version converts lost update into wait/retry |
| Multi-row invariant ("sum of allocations ≤ capacity", on-call rule) | Serializable (PG) with retry loop, or explicit guard-row lock | Snapshot isolation alone permits write skew (§6.3) |
| Long analytics transaction | Read-only Repeatable Read / a replica | Never hold write locks or a Serializable slot over minutes of compute |

Universal rules:

1. **Short transactions.** Every second a txn is open it holds locks/snapshots
   and blocks vacuum/cleanup. Fetch inputs, `BEGIN`, do DB work, `COMMIT` —
   never call an external API/network between `BEGIN` and `COMMIT`.
2. **Serializable/RR write failures are normal, not bugs.** Wrap the whole
   transaction in a bounded retry loop with backoff on `40001` / deadlock errors
   (MySQL 1213). Retry the *transaction*, not the failing statement.
3. **Lock ordering discipline.** Always lock rows in the same global order
   (e.g. ascending account_id) to prevent deadlocks in transfer-style code.
4. **Idempotency pairs with transactions.** A committed debit whose HTTP response
   was lost will be retried by the client — without an idempotency key the retry
   debits twice. Transactions make each attempt atomic; idempotency makes retries safe.

> **Mistakes students make (say these out loud, then avoid them):**
> ① "Serializable is always best/safest" — ignoring throughput cost and the retry
> obligation. ② Applying the textbook isolation table to engines verbatim (§6.2).
> ③ Doing read-modify-write in application code without a lock or version check.
> ④ Holding a transaction open across network calls (common in backend services!).
> ⑤ Believing `COMMIT` = "data file written" (§3.4) or that rollback works after commit.
> ⑥ Mixing up ACID-C with CAP-C (§3.2 callout).

---

## Interview Q&A

### Q1. What is a transaction? Explain with an example.
A transaction is a group of operations the database treats as one atomic unit: all commit together or none do. Example: transferring ₹5,000 between accounts is a debit `UPDATE` and a credit `UPDATE` inside `BEGIN … COMMIT` — if the server crashes between them, recovery rolls the debit back instead of destroying money (§2). Without explicit grouping, autocommit makes each statement its own transaction and the crash leaves a half-transfer.
Go deeper: WAL undo/redo recovery decides the outcome after a crash because the log is fsynced before commit is acknowledged.

### Q2. Explain ACID with mechanisms, not just definitions.
Atomicity: undo log / aborted MVCC versions guarantee all-or-nothing. Consistency: declared constraints (`CHECK`, FK, `UNIQUE`) plus app logic ensure valid-state-to-valid-state transitions. Isolation: locking or MVCC snapshots make concurrent transactions behave as if serial. Durability: write-ahead logging — the commit record is fsynced to the WAL before `COMMIT` returns, so recovery can redo committed and undo uncommitted work (§3.5 table).
Go deeper: ACID's Consistency (invariants) is not CAP Consistency (linearizable reads across replicas).

### Q3. What are the isolation levels and their defaults?
Four levels: Read Uncommitted, Read Committed, Repeatable Read, Serializable — each step up prevents more anomalies (§4–5 tables). Defaults differ: PostgreSQL defaults to Read Committed (fresh snapshot per statement), MySQL/InnoDB defaults to Repeatable Read (one snapshot per transaction, plus gap locks). Choosing a level means naming the engine — there is no universal single default.
Go deeper: PostgreSQL Serializable uses SSI and aborts with `40001`; your code must retry the whole transaction.

### Q4. What's the difference between dirty read, non-repeatable read, phantom read and lost update?
Dirty read: you see another transaction's uncommitted data that may roll back. Non-repeatable read: the same row changes between your two reads within one transaction. Phantom: a repeated predicate query gains new rows. Lost update: two transactions read-modify-write the same row and one commit silently overwrites the other — fixed by atomic `UPDATE bal = bal − x`, `SELECT … FOR UPDATE`, or an optimistic version column (§4.5).
Go deeper: lost update with app-level read-modify-write can occur even at Repeatable Read in snapshot engines because disjoint writes don't conflict.

### Q5. Does Repeatable Read prevent phantom reads?
Textbook ANSI: no, phantoms are listed as possible at RR. In practice it splits: PostgreSQL's RR (snapshot isolation) hides phantoms from your reads but permits write skew, while InnoDB's next-key/gap locks block another transaction from inserting into your scanned range, preventing most phantoms. Only Serializable is defined to eliminate the whole anomaly class (§6.2).
Go deeper: the doctors-on-call write-skew example shows an invariant violation that no row lock conflicts and only Serializable or a guard-row lock prevents.

### Q6. Your Serializable transaction fails with a serialization error. Is the database broken?
No — that's the contract. Serializable (especially PostgreSQL SSI) may abort a transaction to preserve serializability; the application must catch the error (`40001` in PG, deadlock/serialization errors in MySQL) and retry the *entire* transaction, ideally with backoff. Programs that issue a single statement and assume success are buggy under any level above Read Committed.
Go deeper: SSI's aborts come from detecting read-write antidependency pivots, and false positives are rare in short transactions.

### Q7. How does a committed transaction survive a crash if the data isn't on disk yet?
Write-ahead logging: before any modified page reaches disk, its log record is written to the WAL; at commit, the commit record is fsynced. After a crash, recovery replays (redo) all committed transactions missing from data pages and undoes (from before-images) anything uncommitted — so the disk data file catches up with the log's decision (§2.3). Checkpoints bound how much log recovery must replay.
Go deeper: weakening settings (`synchronous_commit=off`, `innodb_flush_log_at_trx_commit=2`) trade a bounded durability loss window for commit speed.

### Q8. What is a savepoint, and when would a backend service use one?
A savepoint marks a point inside a transaction you can roll back to without discarding earlier work in that transaction. Use it when part of a flow is optional — e.g. applying a promo code after the main wallet debit: if the promo step fails, roll back to the savepoint and still commit the debit (§7). It's not a partial commit; nothing is durable until the outer `COMMIT`, and in PostgreSQL you *must* roll back to a savepoint to recover from an in-transaction error.
Go deeper: releasing a savepoint merges it into the outer transaction — durability still waits for outer commit.

---

## Self-check (cover and recall)

- [ ] I can walk the bank-transfer crash (§2.2/§2.3) and say exactly what recovery does in each case (undo uncommitted, redo committed).
- [ ] For each ACID letter I can name the mechanism (undo/WAL, constraints, MVCC/locking, WAL+fsync) and the symptom when it's absent (§3.5).
- [ ] I can distinguish ACID-Consistency from CAP-Consistency in one sentence.
- [ ] I can reproduce all four interleaving tables (dirty, non-repeatable, phantom, lost update) from memory with cell values (§4).
- [ ] I can state the per-problem isolation matrix and both defaults: PostgreSQL = Read Committed, MySQL/InnoDB = Repeatable Read (§5).
- [ ] I can answer "does RR stop phantoms everywhere?" with the ANSI vs PostgreSQL vs InnoDB split (§6.2).
- [ ] I can explain write skew (two doctors) and why snapshot isolation permits it while Serializable/SSI catches it (§6.3).
- [ ] I know a `40001`/deadlock under Serializable or RR means *retry the whole transaction*, and transactions must be short and lock in a consistent order (§8).
- [ ] I can write the three lost-update fixes (atomic update, `FOR UPDATE`, optimistic version) from §4.4.
- [ ] I can explain savepoints and the PostgreSQL aborted-transaction-state rule (§7).
- [ ] I can name all six transaction states and say "terminated = committed or aborted" (§1).
- [ ] Quick-fire: "Committed means written to the data file?" — No: log fsynced, pages flushed lazily.
