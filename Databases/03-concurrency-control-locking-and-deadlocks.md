# 03. Concurrency Control & Deadlocks

> Based on Part 11 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf) and LEC-1 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf)

> **Interview TL;DR:** When many users/transactions touch the same rows at once, we must stop
> interleavings from corrupting data — lost updates, reading half-finished writes, balance
> totals changing mid-read. Three families of answers: **locking** (2PL: take S locks to read,
> X locks to write, acquire-then-release in phases), **timestamps** (order transactions by
> start time and abort those who arrive out of order), and **optimistic** checks (assume no
> conflict, verify a version number at write time and retry). Locking buys correctness with
> waiting — and waiting in a circle is a **deadlock**: detect it with a wait-for graph cycle
> and abort a victim, or prevent it with Wait-Die / Wound-Wait. Modern systems (PostgreSQL,
> MySQL InnoDB) mostly combine MVCC snapshots for readers with row locks for writers.

> **Where this sits in Full Notes:** Full Notes does not teach concurrency control as a topic.
> LEC-1 lists *concurrent-access anomalies* among the disadvantages of file-processing systems —
> the reason a DBMS, not flat files shared by many users, must coordinate simultaneous access.
> The later scaling case study mentions deadlock/starvation only as symptoms of an overloaded system.
> So the theory below is grounded in Part 11 of the crash course, with LEC-1 as the anomalies intro.

---

## 1. Why Concurrency Control Exists (60-Second Refresher)

Intuition first. A transaction is a *unit of work* that must look atomic: either all of it
happens or none of it does (`START TRANSACTION ... COMMIT` / `ROLLBACK`). If two transactions
run at the same time and nobody coordinates them, the result depends on scheduling luck —
and luck is not a correctness strategy.

### The three classic corruption stories

Starting table `account`:

| account_id | holder   | balance |
|------------|----------|---------|
| A          | Ravi     | 1000    |
| B          | Meera    | 500     |

**Lost update.** T1 and T2 both read `A.balance = 1000`. T1 adds ₹200 → writes 1200.
T2 adds ₹300 to *its stale copy* → writes 1300. Ravi should have 1500. One update silently
overwrote the other. (Swap "balance" for any shared counter — seats left on a cab booking,
books available in a library — the bug is identical.)

**Dirty read.** T1 debits A (1000 → 800) but has not committed. T2 reads 800, approves a
loan based on it. T1 hits an error and rolls back to 1000. T2 acted on a number that never
really existed.

**Non-repeatable read / phantom.** T1 reads A twice inside one transaction and gets two
different values (someone committed in between), or runs `SELECT ... WHERE balance > 900`
twice and a new row appears the second time (phantom).

Concurrency control = the rules the DBMS uses so that *concurrent* execution is equivalent
to *some serial* (one-after-another) execution. That property is **serializability** — the
gold standard. Isolation levels (Read Committed, Repeatable Read, Serializable) are just
preset strengths of that guarantee; file 02 of this folder covers them in depth.

> **Trap check — "serializable" ≠ "run one at a time physically."** Serializability only
> requires the *result* to match some serial order. Two transactions can genuinely overlap
> in time and still be serializable. Interviewers probe exactly this.

---

## 2. Locking Basics: Shared (S) and Exclusive (X)

### Intuition

A lock is like a token on a row:

- **Shared lock (S)** — "I'm only reading. Others may read too, but nobody may change it
  while I look." A library book being *read* by many people at once.
- **Exclusive lock (X)** — "I'm reading *and* will write. Everyone else waits." One person
  editing the book with a pen; everyone else queues.

### Compatibility matrix

| Held \ Requested | S (read) | X (write) |
|------------------|----------|-----------|
| **S**            | ✅ granted | ❌ wait   |
| **X**            | ❌ wait   | ❌ wait   |

In words: **S–S is the only compatible pair.** X conflicts with everything, including X.
Multiple transactions can hold S on the same row simultaneously; at most one transaction
holds X, and then nobody else holds anything on that row.

Memory hook for interviews: *"Shared means shareable among readers. Exclusive means alone."*

### Two refinements interviewers love

1. **Lock upgrade.** A transaction holding S that later wants to write must *upgrade* S → X.
   Upgrade is granted only when it is the sole S-holder. Classic self-deadlock: T1 and T2
   both hold S on row A (both read it), both try to upgrade to X, both wait forever.
2. **Intent locks (multi-granularity).** If locks can be taken on a whole table *or* a row,
   a transaction taking a row lock first places an *intention* lock on the table saying
   "someone is locking inside me," so table-level requests don't have to scan every row.
   Mention it, don't belabour it — InnoDB does this internally.

### In real SQL

```sql
-- PostgreSQL / MySQL InnoDB: plain SELECT usually takes NO row lock
-- (consistent read of a snapshot — see §8 on MVCC).
SELECT balance FROM account WHERE account_id = 'A';

-- Explicit locking read: take an X lock on matching rows until COMMIT/ROLLBACK
SELECT balance FROM account WHERE account_id = 'A' FOR UPDATE;

-- S lock explicitly (shared among readers, blocks writers):
SELECT balance FROM account WHERE account_id = 'A' FOR SHARE;   -- PostgreSQL (older syntax: FOR SHARE OF / LOCK IN SHARE MODE)
```

> **Dialect note:** MySQL historically wrote `LOCK IN SHARE MODE`; MySQL 8.0+ and PostgreSQL
> accept `FOR SHARE`. `FOR UPDATE` in both engines locks the rows *and* (MySQL, on indexed
> ranges) can take gap locks — see §4.

---

## 3. Two-Phase Locking (2PL)

### Intuition

2PL is a discipline: *"First collect every lock you will ever need. Only then may you start
handing locks back. You may never go back to collecting."* One direction change, never two.

### The two phases and the lock point

```text
Transaction T executes:

  GROWING PHASE                SHRINKING PHASE
  (acquire locks only)         (release locks only)
  --------------------         --------------------
  lock S(A)                    unlock(B)
  read A                       unlock(A)
  lock X(B)  ◄── LOCK POINT    COMMIT
  write B       (last lock acquired / first unlock happens here)
```

```text
time ─────────────────────────────────────────────────────────►

T1:  lock-S(A) ─── read A ─── lock-X(B) ─── write B ─── unlock all ─── COMMIT
     └──────────── GROWING ────┘▲ LOCK POINT└──── SHRINKING ────┘
```

- **Growing phase:** acquire S/X locks, release none.
- **Lock point:** the moment the last lock is acquired (equivalently, the boundary where
  shrinking begins).
- **Shrinking phase:** release locks, acquire none. (In most real systems locks are simply
  held to commit and released all at once — that is the shrinking phase collapsed to a point.)

**Well-formed** transactions take the right lock before touching data (S before read, X
before write). **2PL** = well-formed + never re-enter the growing phase after shrinking
starts. Theorem worth quoting: *every well-formed 2PL schedule is conflict-serializable*,
and the equivalent serial order is the order of lock points. So 2PL *guarantees*
serializability — at the cost of possible deadlocks (§5).

### Worked example — why the phases matter

Two transfers on `account(A=1000, B=500)`:

| Step | T1 (transfer ₹200 A→B) | T2 (read total A+B) |
|------|------------------------|---------------------|
| 1 | `lock-S(A)`, read A=1000 | |
| 2 | `lock-X(B)`, B: 500→700 | `lock-S(A)` ✅ (S–S ok), read A=1000 |
| 3 | `lock-X(A)` — upgrade, waits? T2 holds S(A) → **T1 waits** | `lock-S(B)` ❌ T1 holds X(B) → **T2 waits** |
| 4 | — both waiting — | — **DEADLOCK** (preview of §5) |

Note what 2PL did *not* do here: it did not prevent the deadlock. It prevented a *wrong
answer*. Different protocols fix different failures — say that sentence in interviews.

### Strict 2PL vs basic 2PL — why recoverability cares

> **Interview trap / misconception:** "2PL prevents dirty reads." *Basic* 2PL does **not**.
> Strict 2PL does.

Basic 2PL allows a transaction to release its X lock on row A *before* committing. Schedule:
T1 writes A (1000→800), unlocks A, T2 reads A=800 and writes something based on it, then T1
**aborts**. T2 has now consumed a value that never officially existed — on undo, the system
would either have to abort T2 too (**cascading rollback**) or leave corrupt state. Such a
schedule is *not recoverable* (T2 committed before knowing T1 committed).

**Strict 2PL** fixes this with one extra rule: **hold every X lock until commit/abort**
(S locks may be released early; the variant holding S locks too is called *rigorous* 2PL).
Then nobody can read or overwrite uncommitted data, schedules are strict/recoverable, and
undo logging becomes simple. This is why real engines (InnoDB, PostgreSQL) effectively use
strict 2PL for writers: your `FOR UPDATE` lock is released at `COMMIT`, never earlier.
(Recovery mechanics — WAL, undo/redo — are file 07 of this folder.)

| Feature | Basic 2PL | Strict 2PL |
|---------|-----------|------------|
| Locks released before commit? | Yes (start of shrinking) | X locks: **no**, held to end |
| Serializable? | ✅ conflict-serializable | ✅ |
| Dirty reads possible? | Yes | No |
| Cascading rollback possible? | Yes | No |
| Used by real engines? | Textbook only | ✅ (effectively) |

---

## 4. Lock Granularity: Row vs Page vs Table

"The question is never just *whether* to lock, but *how much* to lock at once."

| Granularity | Concurrency | Overhead | Use when |
|-------------|-------------|----------|----------|
| **Row** | Highest — only contended rows wait | Lock per row: memory/time bookkeeping | OLTP: many users, distinct rows (accounts, orders) |
| **Page/block** | Medium — whole page (~8–16 KB of rows) queues behind one lock | Fewer locks | Classic engines; clustered storage where neighbours are touched together |
| **Table** | Lowest — one writer blocks *everyone* | One lock | Bulk loads, `TRUNCATE`, analytics jobs reading everything anyway |

```text
Table lock:     [██████████████████ whole table ██████████████████]  ← T2, T3, ... all wait
Page lock:      [██ page1 ██][██ page2 ██][██ page3 ██]               ← T2 on page3 unaffected
Row lock:       [r1][r2][r3][r4][r5][r6][r7][r8]                      ← only same-row writers wait
```

**Intuition (one line for the interview):** finer grain = more parallelism but more lock
management overhead and more deadlock surface (more locks held = more chances to form a
cycle); coarser grain = cheap bookkeeping but throughput collapses under contention.

### The MySQL gap-lock twist (high-value interview nugget)

InnoDB at Repeatable Read takes **next-key locks** (record + gap) on index ranges for
locking reads and writes. If your `UPDATE`/`SELECT ... FOR UPDATE` hits a *range* — or worse,
matches no indexed rows — InnoDB may lock the gap where rows *would* go, blocking inserts
into that range and creating phantom protection the hard way. That is why the same
`SERIALIZABLE`-ish guarantee costs so much concurrency in MySQL. PostgreSQL instead uses
predicate/SIREAD locks under Serializable (§9) and plain row locks otherwise — same goal,
mechanism differs. If an interviewer asks "why is my update waiting even though the row
doesn't exist?", gap locks are the answer.

---

## 5. Deadlocks

### Intuition

Two people, one narrow corridor each, neither willing to back up:

```text
T1 holds lock on A ──► wants B        T2 holds lock on B ──► wants A
        ▲                                        │
        └──────────── circular wait ─────────────┘
```

### Worked wait-for graph

Scenario: `account(A=1000, B=500)`. T1 transfers A→B; T2 transfers B→A (opposite lock order —
the classic application bug).

```text
Step 1:  T1: SELECT ... FOR UPDATE WHERE account_id='A'   → holds X(A)
Step 2:  T2: SELECT ... FOR UPDATE WHERE account_id='B'   → holds X(B)
Step 3:  T1: ... WHERE account_id='B' FOR UPDATE          → WAITS for T2
Step 4:  T2: ... WHERE account_id='A' FOR UPDATE          → WAITS for T1

Wait-for graph (edge X → Y means "X waits for a lock held by Y"):

        T1 ──────────────────► T2
        ▲                      │
        │                      ▼
        └──────────────────────┘   ← directed cycle = DEADLOCK
```

**Detection rule (exactly one sentence):** build the wait-for graph; deadlock exists **iff**
it contains a cycle. Real engines build this graph periodically (or on lock-wait timeout)
and break the cycle by aborting a **victim** transaction, releasing its locks, and letting
the others proceed. The victim's client gets an error and must retry.

**Victim selection** — pick least damage, not arbitrary:

| Criterion | Why |
|-----------|-----|
| Least work done (fewest operations/log records) | Cheapest rollback |
| Fewest locks held | Frees the most waiters fastest |
| Youngest transaction | Has invested least; also preserves oldest progress |
| Not repeatedly the same transaction | Prevents starvation/thrash (see §6) |

In practice: MySQL InnoDB picks a victim by heuristic (typically the transaction with the
least undo log / least work, error `1213: Deadlock found`); PostgreSQL detects the cycle in
its wait-for graph and aborts one participant (error `40P01`). Either way the *application*
must catch and retry — a deadlock is not a crash, it is a retryable event.

> **Trap:** "Long lock wait = deadlock." No. A long wait can be a healthy slow transaction
> queued behind a batch job. Deadlock is specifically a *cycle*; timeouts are a blunt
> fallback, cycle detection is the precise tool. Also: 2PL does not prevent deadlocks.

---

## 6. Deadlock Prevention: Wait-Die and Wound-Wait

Detection reacts after the fact. **Prevention** timestamps every transaction at start
(smaller timestamp = older) and uses age to decide *who may wait for whom*, so a wait-for
cycle can never form.

Notation below: T1 has TS=10 (older), T2 has TS=20 (younger). T1 holds B, waits on nothing;
T2 holds A.

### Wait-Die ("older waits, younger dies")

| Requester → holder | Ages | Decision |
|--------------------|------|----------|
| Younger requests lock held by **older** | T2 → wants B (held by T1) | T2 **dies** (aborted, restarted later) |
| Older requests lock held by **younger** | T1 → wants A (held by T2) | T1 **waits** |

Why no cycle: waits only ever go older → younger. A cycle would need an edge going
younger → older somewhere. Impossible. ✔

Restart detail that prevents starvation: the restarted transaction **keeps its original
(old) timestamp**, so it steadily becomes the oldest contender and eventually just waits
and wins.

### Wound-Wait ("older wounds, younger waits")

| Requester → holder | Ages | Decision |
|--------------------|------|----------|
| Older requests lock held by **younger** | T1 → wants A (held by T2) | T1 **wounds** T2: abort T2, grant lock to T1 |
| Younger requests lock held by **older** | T2 → wants B (held by T1) | T2 **waits** |

Why no cycle: waits only ever go younger → older, and older transactions never wait — they
preempt. No directed cycle possible. ✔ Restart detail: the wounded transaction is restarted
with a **new** (larger) timestamp, so it comes back as a younger transaction.

### Side-by-side

| Aspect | Wait-Die | Wound-Wait |
|--------|----------|------------|
| Older requests younger's lock | Waits | **Wounds (aborts) younger** |
| Younger requests older's lock | **Dies** | Waits |
| Who gets aborted | Younger (self-inflicted) | Younger (by the older) |
| Restart timestamp | Original retained | New, larger |
| Starvation risk | Low (age retained → eventually oldest) | Low, but youngest can be wounded repeatedly by a stream of older work |
| Used by | Textbook; conceptually close to some OCC variants | Textbook; similar spirit to priority/yielding in schedulers |

### Starvation note (both families)

Prevention eliminates *deadlock* (no cycle), not all unfairness. A transaction can still be
aborted again and again: in wait-for-graph victim selection if the DB keeps picking it; in
wait-die if it keeps arriving younger than holders; in wound-wait if long-running older
transactions keep wounding it. Mitigations that honest systems use: retain original
timestamps on restart, add small random backoff between retries, and let victim choice
consider "how many times has this one already been rolled back." Interview line: *"Deadlock
freedom ≠ starvation freedom."*

---

## 7. Timestamp-Ordering (TO) Protocol

Locking is not the only way. **Timestamp ordering** assigns each transaction a unique
timestamp `TS(T)` at start (monotonic counter / clock) and declares: transactions must
appear to execute in timestamp order. No locks at all — instead, out-of-order access →
abort and restart with a new timestamp.

### The metadata and the two rules

Every data item Q remembers:

- `ReadTS(Q)` — largest TS of any transaction that successfully read Q
- `WriteTS(Q)` — largest TS of any transaction that successfully wrote Q

| Operation by T on Q | Rule | If violated |
|---------------------|------|-------------|
| `read(Q)` | Allowed iff `TS(T) ≥ WriteTS(Q)`; then `ReadTS(Q) = max(ReadTS(Q), TS(T))` | **Abort T**, restart with new TS |
| `write(Q)` | Allowed iff `TS(T) ≥ ReadTS(Q)` **and** `TS(T) ≥ WriteTS(Q)`; then `WriteTS(Q) = TS(T)` | **Abort T**, restart with new TS |

Intuition: you may read a value only if no *younger* transaction has already overwritten it
(you should have run before them); you may write only if no younger transaction has already
read or written it (your write would invalidate their result). The trivial variant
(**Thomas' Write Rule**) additionally *ignores* a write when `TS(T) < WriteTS(Q)` instead of
aborting — the write is obsolete anyway.

### Worked example, stepped row by row

Item `A.balance`, initially `ReadTS=0, WriteTS=0`. Three transactions started: T1 `TS=10`
(oldest), T2 `TS=20`, T3 `TS=30`, but they execute interleaved:

| Step | Action | Check | Result | ReadTS(A) | WriteTS(A) |
|------|--------|-------|--------|-----------|------------|
| 1 | T2 `write(A=900)` | 20 ≥ 0 and 20 ≥ 0 ✅ | OK, write proceeds | 0 | 20 |
| 2 | T3 `read(A)` → 900 | 30 ≥ 20 ✅ | OK | 30 | 20 |
| 3 | T1 `read(A)` | 10 ≥ 20? ❌ | **T1 aborted**, restart `TS=40` | 30 | 20 |
| 4 | T1 (restarted, TS=40) `read(A)` | 40 ≥ 20 ✅ | OK, reads 900 | 40 | 20 |
| 5 | T2 `write(A=950)` (late second write) | 20 ≥ 40 (ReadTS)? ❌ | **T2 aborted**, restart `TS=50` | 40 | 20 |

Step 3 is the heart of TO: T1 is older than T2, so in timestamp (serial) order T1 should
have read the *pre-900* value. Allowing it to read 900 would contradict the declared order —
so T1 dies and retries "as a younger transaction" (TS=40), after which reading 900 is legal.

### TO vs 2PL in one breath

| | 2PL (locking) | Timestamp ordering |
|---|---|---|
| Mechanism | Wait for locks | Abort if out of order |
| Blocking | Transactions wait (can deadlock) | No waiting, but aborts/restarts |
| Rollback waste | Low (waits are usually granted) | Higher under contention (work thrown away) |
| Deadlocks | Possible | Impossible (no waits) |
| Starvation | Possible (repeated victim) | Restart gets larger TS → eventually runs after contenders finish |

> **Source simplification corrected:** crash-course notes often say "if a transaction touches
> data accessed by a newer one it rolls back." The precise split matters: it is the
> **older transaction arriving late** that aborts (steps 3 and 5 above), checked against
> `ReadTS`/`WriteTS` separately for reads vs writes — not a blanket rule about "newer access."

---

## 8. Optimistic Concurrency (OCC) — the API-Era Contrast

Pessimistic locking (2PL) assumes conflicts are likely and locks *before* conflict. **OCC**
assumes conflicts are rare: read and compute freely, *validate at commit*, abort only if
someone changed your data meanwhile.

Classic OCC has three phases: **read** (work on copies), **validation** (check: did any
transaction commit writes to my read/write set during my execution?), **write** (apply).
Modern database form is simpler and is what you'll actually write in backend code — a
**version column**:

```sql
CREATE TABLE wallet (
    wallet_id  BIGINT PRIMARY KEY,
    balance    NUMERIC(12,2) NOT NULL,
    version    INT NOT NULL DEFAULT 0
);

-- Read (no lock):  SELECT balance, version FROM wallet WHERE wallet_id = 42;  -- → (1000.00, 7)

-- Blind-but-guarded write: succeed ONLY if version is unchanged
UPDATE wallet
SET balance = 800.00, version = version + 1
WHERE wallet_id = 42 AND version = 7;
-- 1 row updated  → you won the race, commit.
-- 0 rows updated → someone else committed first. Re-read and retry (or return 409 Conflict).
```

The HTTP cousin is `ETag` / `If-Match`: client sends the ETag it saw (`W/"v7"`); server
updates only if it still matches, else `412 Precondition Failed` / `409 Conflict`. Same
idea, two layers.

| | Pessimistic (locking/2PL) | Optimistic (OCC/version) |
|---|---|---|
| When conflict cost is paid | Up front (waiting) | At commit (abort/retry) |
| Best when | High contention, short critical sections | Low contention, read-heavy, long think time between read & write |
| Failure mode | Deadlocks, lock waits | Retry loops / wasted work under contention |
| Typical spot | `SELECT ... FOR UPDATE` inside one DB transaction | REST APIs, `version` columns, ETags |

> **Interview line:** "Optimistic = assume no conflict, detect at commit. Pessimistic =
> assume conflict, prevent it with locks. Choose by contention, not by fashion."

---

## 9. MVCC in One Minute (mechanism detail: file 02)

**Multi-Version Concurrency Control** is modern PostgreSQL/InnoDB's main read path: instead
of overwriting a row in place, a writer creates a **new version**; each transaction reads
the newest version committed before its snapshot. Consequences worth saying out loud:

- **Readers don't block writers and writers don't block readers** (plain `SELECT` vs
  `UPDATE` on the same row proceed concurrently) — this is why dashboards don't stall
  checkouts.
- **Writers still conflict with writers** on the *same row*: second updater waits for the
  first to commit/abort, then re-evaluates (PostgreSQL) or fails (unique/version checks).
- What a reader sees is its **snapshot** — Repeatable-Read-style stability for free in
  MySQL InnoDB and PostgreSQL Repeatable Read; Read Committed simply takes a fresh snapshot
  per statement.

Nuances an interview candidate should correct in the classic textbook table ("MySQL default = Repeatable
Read prevents phantoms, PostgreSQL default = Read Committed"): both engines are MVCC-based,
so plain reads rarely take row locks at all. MySQL's Repeatable Read adds next-key/gap locks
on *locking* reads and writes to stop phantoms there; PostgreSQL's Serializable uses SSI
(Snapshot Isolation with predicate locks) and *aborts* dangerous transactions rather than
locking everything — stronger guarantee, paid for in serialization failures the app must
retry. "Serializable" therefore does not mean the same mechanism (or cost) in both engines.
File 02 unpacks isolation levels; here just remember: **MVCC for reads, locks for writers.**

---

## 10. The Interviewer Probe Chain

A good interviewer rarely stops at definitions. Expect this ladder — rehearse climbing it:

1. *"What is a deadlock?"* → Circular wait for locks (step 1 of §5).
2. *"How does the DB detect it?"* → Wait-for graph cycle (§5).
3. *"Which transaction do you abort?"* → Victim: least work/locks, youngest (§5 table).
4. *"Can you prevent it instead?"* → Wait-Die / Wound-Wait timestamps (§6), or lock ordering (§11).
5. *"2PL guarantees serializability — does it guarantee no deadlocks?"* → **No.** Correctness ≠ progress (§3).
6. *"Your API does read-modify-write without `FOR UPDATE`. What's the bug?"* → Lost update; fix with `FOR UPDATE` in a transaction *or* OCC version check (§8, §11).
7. *"Why does PostgreSQL Serializable abort my transaction instead of blocking?"* → SSI detects dangerous read-write structures and aborts one (§9).

If you can walk 1→7 without hand-waving, you are past standard interview depth on this topic.

---

## 11. What To Do In Code (Backend Engineer's Practical Checklist)

1. **Lock ordering discipline.** Always lock rows in the same global order (e.g., ascending
   `account_id`). Two transfers in opposite order are the entire deadlock story of §5; one
   `ORDER BY` in your locking query kills most of them:

   ```sql
   BEGIN;
   SELECT * FROM account WHERE account_id IN ('A','B') ORDER BY account_id FOR UPDATE;
   -- both rows locked, in canonical order, before any UPDATE happens
   UPDATE account SET balance = balance - 200 WHERE account_id = 'A';
   UPDATE account SET balance = balance + 200 WHERE account_id = 'B';
   COMMIT;
   ```

2. **Keep transactions tiny.** Do no HTTP calls, no file I/O, no user "think time" between
   `BEGIN` and `COMMIT`. Every open transaction holds locks hostage; at scale that is
   throughput and connection/memory resources burning for nothing.
3. **Lock late, unlock... never early.** Acquire `FOR UPDATE` locks as close to the write as
   possible; rely on commit to release them (strict 2PL). Don't hold locks across
   application logic you don't control.
4. **Retry deadlocks & serialization failures — with backoff and idempotency.** MySQL error
   `1213`, PostgreSQL `40P01` (deadlock) and `40001` (serialization failure) are *expected*
   under contention, not bugs. Retry the whole transaction a bounded number of times with
   jittered backoff, and make the operation safe to replay (idempotency keys) before you do.

   ```text
   for attempt in 1..5:
       try: run transaction; commit; break
       catch DeadlockError / SerializationError:
           if attempt == 5: raise
           sleep(backoff(attempt) + random jitter)   -- same retry instant = re-collision
   ```

5. **Index what you lock.** Unindexed `FOR UPDATE` scans lock far more than intended (MySQL
   gap locks, §4). Lock by primary key whenever possible.
6. **Prefer OCC for cross-request updates.** If the read and write are in different HTTP
   requests (form edit, profile update), you cannot hold a DB lock across user think time —
   use the `version` column / ETag pattern (§8) and return `409` on mismatch.
7. **Use `SKIP LOCKED` for job queues.** Workers claiming jobs with
   `SELECT ... FOR UPDATE SKIP LOCKED LIMIT 1` avoid blocking each other entirely — a very
   common real pattern (works in PostgreSQL and MySQL 8). Mention it; interviewers light up.
8. **Set timeouts deliberately.** `lock_wait_timeout` (MySQL) / `lock_timeout` (PostgreSQL)
   bound how long a request may queue for a lock before failing — fail fast beats an
   unbounded queue melting your connection pool.

### Mistakes students make (say the opposite of each)

- Holding a transaction open while calling another service.
- Locking rows in application-given order (user-supplied list order = random lock order).
- Catching a deadlock and retrying *inside the same transaction* (aborted means aborted —
  restart the whole unit, idempotently).
- Adding `FOR UPDATE` "just in case" everywhere — you just serialized your whole API.
- Assuming Read Committed means "no anomalies": lost update via read-modify-write in app
  code still happens without a lock or version check (§1).

> **Common interview trap — "SELECT ... FOR UPDATE prevents deadlocks because we locked
> first."** Locking first prevents *lost updates*. Lock *acquisition order* between two
> transactions is precisely what *creates* deadlocks when the orders differ (§5). Order is
> the fix; the lock alone is not.

---

## Interview Q&A

**Q1. What is the difference between a shared lock and an exclusive lock?**
A shared (S) lock allows multiple transactions to read the same row simultaneously but
blocks writers; an exclusive (X) lock allows exactly one transaction to read and write,
blocking all others. S–S is the only compatible pair — X conflicts with S and X alike.
Said in an API context: `FOR SHARE` vs `FOR UPDATE`.

**Q2. Explain two-phase locking and the lock point.**
2PL forces a transaction to finish acquiring all its locks (growing phase) before releasing
any (shrinking phase); it can change direction only once. The lock point is where the last
lock is acquired — lock-point order gives the equivalent serial order, which is why 2PL
schedules are conflict-serializable. Strict 2PL additionally holds X locks until
commit/abort so nobody reads uncommitted data.
*Go deeper:* basic 2PL can read dirty data and cause cascading rollbacks; strict 2PL is
what real engines effectively run (§3).

**Q3. What is a deadlock, and how does a DBMS resolve it?**
A deadlock is a circular wait: T1 holds A and waits for B while T2 holds B and waits for A.
The DBMS builds a wait-for graph and detects a cycle, then aborts a victim — ideally the
transaction with the least work done and fewest locks — and the application retries it.
Errors: MySQL `1213`, PostgreSQL `40P01`.
*Go deeper:* prevention via Wait-Die/Wound-Wait removes cycles structurally (§6).

**Q4. Differentiate Wait-Die and Wound-Wait.**
With timestamps (smaller = older): in Wait-Die an older transaction waits for a younger
holder while a younger requester dies; in Wound-Wait an older transaction wounds (aborts)
the younger holder while a younger requester waits. Both make waits one-directional, so no
cycle — hence no deadlock — can form.
*Go deeper:* wait-die restarts keep the original timestamp (starvation guard); wound-wait
restarts get a fresh one (§6).

**Q5. How does timestamp-ordering concurrency control work?**
Each transaction gets a start timestamp; each data item tracks `ReadTS` and `WriteTS`. A
read aborts if the transaction is older than the last writer; a write aborts if it is older
than the last reader or writer — in both cases it restarts with a new timestamp. No locks,
no waiting, no deadlocks, but more wasted work under contention.
*Go deeper:* retreat — Thomas' Write Rule silently drops obsolete writes instead of
aborting (§7).

**Q6. Locking vs optimistic concurrency — when do you choose which?**
Locking (pessimistic) prevents conflicts up front and suits short, highly contended
transactions inside one DB session. Optimistic concurrency reads without locks and validates
a version at write time (`UPDATE ... WHERE version = ?`), suiting low contention and
read-modify-write spanning separate API requests, with `409 Conflict` on mismatch.
*Go deeper:* ETag/`If-Match` is the same pattern at the HTTP layer (§8).

**Q7. Why don't readers block writers in PostgreSQL?**
Because of MVCC: writers create new row versions and readers read a committed snapshot, so
plain reads and writes proceed concurrently. Writers still serialize against each other on
the same row — the second waits, then re-checks against the newest committed version.
*Go deeper:* MySQL InnoDB is also MVCC; its gap/next-key locks on locking reads are where
the locking behaviour actually lives (§4, §9).

**Q8. Your transfer endpoint intermittently returns deadlock errors under load. Fix?**
First, lock both accounts in one canonical order (`ORDER BY account_id ... FOR UPDATE`) to
remove the opposite-order cycle. Second, keep the transaction short and index-supported.
Third, catch deadlock/serialization errors and retry the whole idempotent transaction with
backoff — deadlocks under contention are normal, unhandled ones are the bug.
*Go deeper:* add `lock_timeout` so pathological waits fail fast instead of draining the pool (§11).

---

## Self-check (cover and recall)

- [ ] I can state the S/X compatibility matrix and explain the S→X upgrade deadlock.
- [ ] I can draw 2PL's growing/shrinking phases, mark the lock point, and say what serial
      order 2PL guarantees.
- [ ] I can explain strict vs basic 2PL with the dirty-read/cascading-rollback scenario —
      in one breath.
- [ ] I can justify row vs page vs table granularity in one line each, and name MySQL's
      gap/next-key lock surprise.
- [ ] Given T1 holds A wants B, T2 holds B wants A, I can draw the wait-for graph, spot the
      cycle, and pick a victim with reasons.
- [ ] I can recite Wait-Die and Wound-Wait rules and *why* neither can deadlock, including
      the restart-timestamp difference and the starvation caveat.
- [ ] I can run the timestamp-ordering rules on `ReadTS`/`WriteTS` for a read and a write
      and predict abort/allow.
- [ ] I can write the OCC `UPDATE ... WHERE version = ?` pattern and its `0 rows` meaning,
      plus the ETag equivalent.
- [ ] I can explain in two sentences why MVCC readers don't block writers, and name the
      SSI nuance behind PostgreSQL Serializable.
- [ ] I can list my code checklist: lock ordering, tiny transactions, retry with backoff,
      index what I lock, `SKIP LOCKED` for queues.
