# 11. Partitioning, Sharding & Scaling

> Based on LEC-18 and LEC-19 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf)

> **Interview TL;DR:** Partitioning slices one logical dataset into smaller, separately manageable pieces; sharding is the distributed form — horizontal partitioning of rows across nodes plus a routing layer that sends each request to the node(s) holding its data. Vertical partitioning slices columns, horizontal partitioning slices rows. You partition when one server's storage, CPU, or request rate — *measured*, not guessed — is the bottleneck, and cheaper levers (queries, indexes, pooling, caching, a bigger box, read replicas) no longer suffice. The cab-booking ladder in §8 is the order to reason in: optimise → scale up → split reads from writes → multiple primaries → split by function → shard → split by datacentre. Every rung fixes one symptom and creates one new problem, which is the next rung's trigger.

---

## 1. Partitioning — First Principles

A big problem is easier to handle in pieces. Partitioning applies that idea to stored data: a large relation (and its indexes) is divided into smaller slices called **partitions**, and queries are rewritten — by the engine, a declarative partition scheme, or a routing layer — to touch only the slices they need instead of the whole giant table.

```text
One huge table:  bookings (say, 500M rows, growing daily)
Without partitions:  every query scans / contends with the whole structure
With partitions:     bookings_2025H1 | bookings_2025H2 | bookings_2026H1 …
                     "trips last month" ──▶ touches bookings_2026H1 only
```

Two facts learners blur — say them precisely in interviews:

1. **A partition is a slice of data, not necessarily a different server.** A single database server can hold many partitions of one table (e.g. monthly partitions on one PostgreSQL/MySQL instance). Partitioning *within* one node buys manageability and query pruning but no extra hardware capacity.
2. **Sharding is partitioning *across* nodes (§5).** When slices live on different machines, you add a routing layer, and the hard distributed-systems problems (cross-node joins, transactions, rebalancing) arrive with it.

> **Accuracy correction to the source:** LEC-18 point 2 introduces partitioning as dividing objects "into separate servers." That is the distributed case. The general definition — splitting stored data into smaller slices managed separately — also covers single-server partitioning. Naming both cases shows you know where the real complexity lives: it is the *across-servers* part, not the slicing itself.

---

## 2. Vertical vs Horizontal Partitioning

### 2.1 Vertical Partitioning — Slice by Columns

Vertical partitioning cuts a relation **column-wise**: each resulting table keeps the primary key plus a subset of columns.

Worked example — a `riders` table in a cab-booking app, split by how columns are used:

```sql
-- Before: one wide table
riders(rider_id, name, phone, home_city,
       preferred_car_type, accessibility_notes,   -- rarely read, text-heavy
       payment_method_token, billing_address)     -- sensitive, rarely read

-- After vertical partitioning:
riders_core   (rider_id, name, phone, home_city)                 -- DB-A: hot, tiny rows
riders_extra  (rider_id, preferred_car_type, accessibility_notes) -- DB-B: cold, wide
riders_billing(rider_id, payment_method_token, billing_address)   -- DB-C: isolated
```

Stepping through a lookup — "show rider 42's phone and preferred car type":

```text
1. SELECT name, phone FROM riders_core   WHERE rider_id = 42;   -- DB-A
2. SELECT preferred_car_type
     FROM riders_extra                   WHERE rider_id = 42;   -- DB-B
3. App joins the two results on rider_id = 42.
   Cost: 2 round trips + a join the database used to do for free.
```

Consequences to state out loud:

- **Complete tuple = join across partitions.** If a query needs columns from both sides, you pay a join (or two fetches + app-side join). Vertical partitioning therefore suits *column-access skew*: a few hot narrow columns read constantly, wide/cold/sensitive columns read rarely.
- It can live **on one server** too (moving cold columns out keeps the hot table's pages dense and cache-friendly) — that is a storage optimisation, not a scale-out.
- It does **not** spread row volume: every rider still has a row in each vertical slice, so past a point the slices grow just as relentlessly.

### 2.2 Horizontal Partitioning — Slice by Rows

Horizontal partitioning cuts a relation **row-wise**: each partition holds complete tuples for a disjoint subset of rows.

Worked example — the same `bookings` table split by month:

```text
bookings_2026_01 : all rows with pickup_at in Jan 2026   (complete trips)
bookings_2026_02 : all rows with pickup_at in Feb 2026
bookings_2026_03 : all rows with pickup_at in Mar 2026
```

Stepping through two queries:

```text
Query A: "driver 7's trips yesterday"
  ──▶ partition pruning: yesterday ∈ Mar 2026 ──▶ search ONLY bookings_2026_03.
      Jan/Feb partitions are never opened. Rows touched ≈ yesterday's trips.

Query B: "total trips ever"
  ──▶ no single partition answers it ──▶ must combine all partitions
      (UNION ALL / aggregate per partition, then sum). This is the
      scatter-gather shape in its mild, single-server form (§6).
```

Key property: each horizontal partition is an **independent chunk of complete tuples**. A query whose filter aligns with the partition key touches one partition; a query that ignores the partition key pays for all of them. *Partition-key choice is destiny* — the same lesson as shard-key choice in §5.

### 2.3 Side-by-Side

| Aspect | Vertical partitioning | Horizontal partitioning |
|---|---|---|
| Cut direction | Columns (relation sliced vertically) | Rows (relation sliced horizontally) |
| Each piece contains | PK + subset of columns; incomplete tuples | Complete tuples for a row subset |
| Reassembling one full row | Join across pieces on PK | Already whole — no join needed |
| Main win | Hot/cold column separation; narrow hot rows; isolate sensitive columns | Bounded scan size; per-slice maintenance; basis for scale-out |
| Main cost | Cross-piece joins on most reads | Queries ignoring the partition key touch every slice |
| Scales write volume? | No — every slice still grows per row | Yes, if slices sit on different nodes (→ sharding) |
| Typical use | Widely-varying column access heat | Time-/tenant-/region-keyed data with keyed queries |

> **Trap:** "Vertical partitioning = scale-up, horizontal = scale-out." Direction of cut and direction of scaling are independent axes. You can horizontally partition rows *within* one server (monthly partitions), and you can vertically split columns *across* servers. What matters for scale-out is whether **rows** are spread so different nodes absorb different requests.

---

## 3. When to Partition — and What You Get

### 3.1 Triggers (LEC-18, sharpened)

Partition when you can point at a measurement:

1. **Dataset too large to manage as one unit** — backups, index rebuilds, `ALTER TABLE`, and vacuum/maintenance on a multi-billion-row table take hours and lock risk; partitioning bounds each operation to one slice (drop last year's partition ≈ instant retention).
2. **Request volume makes single-server access too slow** — response times climb because one CPU/IO path serves every query, so slicing is what lets queries run in parallel on separate hardware.

Implicit third trigger, worth naming: **retention/archival boundaries** (keep 13 months hot, archive the rest) and **tenant/regional isolation** requirements. Notice none of these is "traffic feels high" — in an interview, attach a number: rows, queries/sec, p99 latency, maintenance window.

### 3.2 Advantages (LEC-18 list, with mechanisms)

| Advantage | Mechanism — say *why*, not just the word |
|---|---|
| Parallelism | Slices on different nodes (or queries per partition) execute concurrently; scans and maintenance overlap |
| Performance | Pruning: keyed queries scan one slice instead of the whole table; smaller indexes fit cache better |
| Availability | A slice can be maintained, rebuilt, or taken offline while others serve; failure blast radius shrinks to one slice (if replicated, §5) |
| Manageability | Partition-level backup, archival, drop, index build, and retention are bounded operations |
| Cost | Scale-out on commodity nodes can be cheaper than ever-bigger scale-up hardware (§8, Pattern 2) — *can* be, not always: sharding adds engineering/ops cost that may dwarf hardware savings at small scale |

That last row is the interview-grade nuance: partitioning is an optimisation with a price tag in complexity. At small scale a bigger single server is usually the *correct* engineering choice, which is exactly the ladder in §8.

---

## 4. Distributed Database — Definition

**Definition (LEC-18):** a single logical database, spread across multiple locations (servers) and logically interconnected by a network — the product of applying partitioning/sharding (and clustering) techniques.

Unpack "single logical database" for the interviewer: applications query *one* logical dataset; the system hides (or exposes) where pieces live. Everything in §5–§6 is about how much hiding is real: routing can hide placement for point lookups, but cross-node joins and transactions leak the distribution straight back out. A useful one-liner:

```text
Distributed database = one logical dataset
                     + data physically spread by partitioning/sharding
                     + a network + coordination layer holding it together
   ⇒ gains: capacity and parallelism beyond one node
   ⇒ costs: latency, partial failure, consistency coordination, rebalancing
```

---

## 5. Sharding — Horizontal Partitioning + a Routing Layer

### 5.1 Definition

**Sharding is the technique used to implement horizontal partitioning across servers.** Instead of all data sitting on one instance, rows are split among many instances (**shards**), and a **routing layer** forwards each request to the instance(s) that actually hold the relevant data.

```text
                        ┌─▶ Shard 0 ── holds rows where hash(city_id) mod 3 = 0
App ──▶ Router ─────────┼─▶ Shard 1 ── holds rows where hash(city_id) mod 3 = 1
  (routing layer        └─▶ Shard 2 ── holds rows where hash(city_id) mod 3 = 2
   computes the shard
   from the shard key)
One user query may need 1 shard (keyed lookup) or all shards (global question, §6).
```

Every shard typically runs the **same schema** — sharding differs from partitioning-by-function (§8, Pattern 5), where different databases hold *different kinds* of data. Same tables everywhere, disjoint row subsets: that sentence is the sharding definition interviewers want.

### 5.2 Shard-Key Strategies

The **shard key** decides which shard a row lives on. Three classic strategies:

| Strategy | Rule | Strength | Weakness |
|---|---|---|---|
| Hash | `shard = hash(key) mod N` | Even spread regardless of key distribution | Range queries ("all trips in March") scatter to every shard; adding nodes remaps almost every key (→ re-sharding pain, §5.4) |
| Range | key intervals → shards (`A–M → shard 0`, `N–Z → shard 1`) | Range scans/locality are single-shard; easy to add a shard at the end | Skewed or monotonic keys (timestamps, autoincrement IDs) pile onto one hot shard |
| List / directory | Explicit key → shard mapping table | Full control (pin big tenants, move them when hot) | Mapping service is itself a thing to run and keep consistent |

Choosing the key = choosing your dominant query. Stepped example, hash by `city_id` in a cab-booking app with 3 shards:

```text
hash('Pune')   mod 3 = 0  ──▶ Pune trips live on Shard 0
hash('Indore') mod 3 = 1  ──▶ Indore trips live on Shard 1
hash('Surat')  mod 3 = 2  ──▶ Surat trips live on Shard 2
hash('Nagpur') mod 3 = 1  ──▶ Nagpur trips also on Shard 1

Write a Pune booking   ──▶ router hashes city_id='Pune' ──▶ Shard 0 INSERT.
Read Pune trips        ──▶ same hash ──▶ Shard 0 SELECT.  One shard touched ✓
Read "all trips today" ──▶ no city in query ──▶ router cannot prune ──▶ ALL shards (§6) ✗
```

Bad shard keys to name on sight: **autoincrement/timestamp** (monotonic → newest shard takes ~all writes, a *hot shard*), **low-cardinality** such as country with 3 values over 50 shards (shards 3–50 empty), and **unqueried attributes** (data spread perfectly, queries scatter perfectly).

### 5.3 Pros and Cons (LEC-18, mechanised)

**Pros**

- **Scalability:** write and storage capacity grow with node count — the one thing scale-up (§8, Pattern 2) cannot do indefinitely.
- **Availability (conditional):** shards are independent failure units; one shard down need not take the whole logical database down — *provided each shard is itself replicated*. Unreplicated sharding trades one big failure domain for N small ones; a dead shard = dead slice of data. Saying "sharding gives availability" without the replication caveat is a known oversimplification to correct.

**Cons**

- **Complexity:** someone must build/operate the partition mapping and routing layer, handle shard failures, cross-shard operations, and schema changes × N shards.
- **Non-uniformity → re-sharding:** data and traffic rarely spread evenly forever (one city outgrows its shard). Moving rows between shards (**re-sharding**, §5.4) is operationally heavy.
- **Analytical queries suffer:** data spread across instances makes whole-dataset questions a scatter-gather problem (§6).

### 5.4 Re-sharding and Rebalancing

**Re-sharding** = changing the mapping of rows to shards: adding/removing shards, splitting a hot shard in two, or changing the shard key. With naive `hash mod N`, going 3 → 4 shards remaps roughly 3/4 of all rows — copying most of the database while it serves traffic, with dual-write or catch-up replication during the move.

Two standard mitigations worth naming:

- **Consistent hashing:** each key maps to a point on a ring; adding a node remaps only the keys near that node's arc (≈ 1/(N+1) of data), not everything.
- **Virtual shards / fixed shard count:** hash into, say, 256 *logical* shards placed on physical nodes; adding a node moves whole logical shards (bounded, predictable moves) instead of rehashing keys.

> **Trap:** "We'll just re-shard when it gets uneven." Re-sharding a live, write-heavy database is one of the most delicate operations in systems engineering. The time to choose a shard key with headroom (and a strategy that makes future moves cheap) is *before* the data lands — this is why shard-key choice is called out as a design decision, not an implementation detail.

---

## 6. Scatter-Gather — Why Analytical Queries Hurt

**Scatter-gather:** a query that cannot be routed to one shard is *scattered* to all (or many) shards, each computes a partial result, and results are *gathered* and merged at the router/app.

Worked example — "total completed trips per city today", shards keyed by `city_id`:

```text
SCATTER:  router sends "COUNT(*) WHERE status='COMPLETED' AND date=today"
          to Shard 0, Shard 1, Shard 2   (no city in the filter → no pruning)
GATHER:   Shard 0 ──▶ (Pune, 12,400)
          Shard 1 ──▶ (Indore, 9,870), (Nagpur, 7,210)
          Shard 2 ──▶ (Surat, 15,300)
MERGE:    router/app unions partials, sorts/finalises, returns one answer.
Cost:     N× network fan-out, N× query execution, merge logic for
          ORDER BY / GROUP BY / LIMIT (top-10 needs top-10 PER shard first!).
```

Stepped cost comparison with a mis-keyed query — "driver 7's trips last week" when shards are keyed by city:

```text
1. Query has driver_id, no city_id ──▶ router cannot hash driver→shard.
2. Scatter to every shard: "WHERE driver_id=7 AND pickup_at ≥ …" × N shards.
3. Most shards return 0 rows; driver lives in one city, but you paid N queries.
4. Fix options: (a) accept scatter for rare admin queries;
   (b) maintain a secondary index/lookup table driver→city (extra consistency work);
   (c) re-shard by driver_id and accept that city queries now scatter instead.
   There is no free choice — the shard key privileges ONE access pattern.
```

This is the deep reason LEC-18 calls sharding "not well suited for analytical type of queries": analytics inherently ask whole-dataset questions ("revenue by month", "top cities"), and whole-dataset questions over sharded data are scatter-gather by construction — expensive per query and awkward for joins across shards. The standard escape is exporting data to a warehouse/OLAP store for analysis (see [06. NoSQL, CAP & Choosing a Database](./06-nosql-cap-theorem-and-choosing-a-database.md) on OLTP vs OLAP) rather than forcing the OLTP shards to answer them.

---

## 7. Scaling Vocabulary — Precise Definitions

The §8 ladder uses these terms constantly; fix their meanings first.

| Term | Precise meaning | Watch-out |
|---|---|---|
| **Scale up** (vertical scaling) | Bigger single instance: more CPU/RAM/faster disk, same node | Ceiling exists; cost rises steeply per unit of capacity near the top; still one failure domain |
| **Scale out** (horizontal scaling) | More instances sharing the workload | You now own partitioning, routing, replication lag, partial failure |
| **Connection pool** | A cache of reusable DB connections held by the app; threads borrow, use, return instead of connecting per request | Pool too small → threads queue waiting; pool too large → DB drowns in context switches. Pooling removes connect/teardown cost, it does not add DB capacity |
| **Cache** | Fast copy of derived/expensive-to-fetch data (often read-through, sometimes in-memory store) in front of the DB | Staleness is the price: cached values are wrong until invalidated/refreshed. Cache *mutable, correctness-critical* data only with a plan |
| **Database redundancy** | Copies of data beyond the single primary (replicas/backups) so one machine's loss or load isn't fatal | Redundancy ≠ consistency: copies lag; reads from them may be stale (§8 Pattern 3). "Or use NoSQL" (LEC-19) is not a synonym — a NoSQL store is a different data model, not a redundancy mechanism |
| **Replication** | Automated copying of writes from a primary to replicas | Async = fast writes, stale-possible reads; sync = fresh, slower, less available. Mechanics and failover live in [10. Types of Databases, Clustering & Replication](./10-types-of-databases-clustering-and-replication.md) |
| **CQRS** | Command Query Responsibility Segregation: **separate models for writes (commands) and reads (queries)** | Strict CQRS models data differently for read vs write (often separate stores with a sync pipeline). The looser, common usage — "writes to primary, reads to replicas" (read/write split) — is technically **primary–replica replication**, Pattern 3 below; LEC-19 uses CQRS in this looser sense. Name both usages; don't claim separate read models when you only split machines |
| **Locality** | Data needed together placed together (same shard/DC) so a query touches local resources | Cross-shard and cross-continent access destroys locality → latency and scatter-gather |
| **Hot shard / skew** | One shard receiving disproportionate data/traffic | Caused by bad key choice + uneven real-world distribution; fixed by re-sharding (§5.4) or key redesign — both painful |

> **Accuracy correction — "cost increases exponentially":** LEC-19 says scale-up cost grows exponentially. The honest version: instance prices rise *superlinearly* near the top of a cloud/hardware range (the biggest box costs far more than 2× the half-size box), and there is a hard ceiling where no bigger box exists. "Steeply rising cost with a hard ceiling" is accurate; "exponential" is rhetoric. In interviews, use the accurate version.

---

## 8. The Scaling Ladder — Cab-Booking Case Study (LEC-19)

### 8.0 The Story Arc

The lecture walks one system uphill: a generic cab-booking app grows from a handful of users to intercontinental scale, and each growth step breaks something specific. The discipline being taught is **step-by-step scaling**: apply the cheapest pattern that fixes the *current measured* symptom, knowing each pattern introduces the *next* problem.

Starting point (pre-Pattern-1): tiny startup, ~10 customers, one small machine holding customers, trips, locations, bookings, and trip history in a single database; ~1 booking per 5 minutes. Perfectly fine — a single small DB is the *right* architecture here.

Then fame arrives: ~30 bookings/minute, API latency climbs, transactions hit deadlocks/starvation/frequent failures, users churn. **Pattern 1** is the response.

### 8.1 Pattern 1 — Query Optimisation, Connection Pooling, Caching, Redundancy

**Trigger symptom:** system outgrew "no optimisation at all" — slow queries and connection churn dominate, but one DB still has raw capacity headroom.

**What to do, stepped:**

```text
1. Query optimisation: indexes for the hot lookups, fix full scans.
      "driver's trips today" full-scanning 50M rows ──▶ indexed lookup. Cheapest win first.
2. Connection pool: app keeps, say, 20 reusable connections.
      Before: every request = TCP + auth + session setup ──▶ borrow from pool, ~0 connect cost.
3. Cache frequently used, non-dynamic data:
      rider profile basics, static location/zone data, recent trip history reads.
      Cache HIT ──▶ answer in ~1ms, DB untouched.
      Cache MISS ──▶ read DB, populate cache, serve.
4. Database redundancy: keep copies (replicas/backups) so the single machine
   is no longer a single point of failure for the data.
```

Row-by-row, one request through Pattern 1 ("open app → see my trip history"):

```text
Request arrives ──▶ borrow conn from pool (no connect handshake)
History screen ──▶ cache lookup key "history:rider42"
   HIT  ──▶ return cached history (DB load avoided; data may be seconds old)
   MISS ──▶ SELECT … WHERE rider_id=42 on pooled connection ──▶ store in cache ──▶ return
History is mostly append-mostly/read-your-rider: brief staleness is acceptable here.
```

**Why this pattern is first:** it costs no new architecture. **New problem it creates:** business grows to a second city, ~100 bookings/minute — and even optimised, one small machine's CPU/IO/connection ceiling is now the wall. → Pattern 2.

> **Accuracy notes:** (a) Cache *non-dynamic* data — LEC-19's own qualifier. Trip history is cacheable precisely because past trips don't change; *live* trip status or wallet balances are not "non-dynamic," and caching those without invalidation/TTL discipline serves wrong answers confidently. (b) A connection pool is not free capacity: 1,000 app threads sharing a pool of 20 still queue on those 20 — pooling removes overhead, the DB's throughput ceiling remains.

### 8.2 Pattern 2 — Vertical Scaling (Scale Up)

**Trigger symptom:** sustained load (~100 bookings/minute, new city onboarded) exceeds the tuned small machine; Pattern-1 optimisations are exhausted.

**What to do:** replace the tiny machine with a bigger one — RAM ×2, SSD ×3, faster CPU. One database, same schema, same queries, zero application redesign. This is why scale-up is seductive: it is the only pattern that changes *nothing* in the code.

**New problem:** scale-up is pocket-friendly only to a point. Each step up costs disproportionately more (top-end instances price superlinearly, §7), and a hard ceiling exists. Meanwhile growth continues: 3 more cities, ~300 bookings/minute, and a single (now expensive) machine must absorb **all reads and all writes**. → Pattern 3.

### 8.3 Pattern 3 — CQRS / Read–Write Split with Replicas

*(Terminology: LEC-19 labels this CQRS in the loose sense — §7. Replication mechanics, sync vs async, and failover are detailed in [10. Types of Databases, Clustering & Replication](./10-types-of-databases-clustering-and-replication.md).)*

**Trigger symptom:** the scaled-up primary cannot handle combined read+write load (≈300 bookings/minute). Reads typically dominate cab apps (history, nearby drivers, profiles), so reads are starving writes.

**What to do:** keep one **primary** accepting all writes; add replica machines that receive replicated data; route **all reads to replicas, all writes to primary**.

```text
                        writes ──────────▶ ┌─────────┐
App ───────────────────▶                   │ PRIMARY │ ──replication──▶ REPLICA 1 ── reads
                                           └─────────┘                  └─▶ REPLICA 2 ── reads
All INSERT/UPDATE/DELETE ──▶ primary only.
All SELECT (history, profiles, driver lists) ──▶ a replica.
Read capacity now scales by adding replicas; write capacity does NOT move.
```

Stepped, with the new problem built in — a rider books a trip, then opens history:

```text
t0  Rider books trip #8812 ──▶ INSERT on PRIMARY ──▶ ACK "booked" ✓
t1  Rider opens Trip History ──▶ routed to REPLICA 1
    replication hasn't arrived yet ──▶ history shows trips up to #8811  ✗ STALE
t2  Replication catches up ──▶ #8812 appears.
```

**New problems (two triggers at once):**

1. **Write saturation:** replicas did nothing for writes; growth (2 more cities) overloads the single primary's write path. → Pattern 4.
2. **Replication lag hurting UX:** the t1 stale read above — users don't see their own just-made booking. Standard mitigations to name: route the writer's own reads to the primary (read-your-writes session), accept lag only on surfaces where staleness is invisible, or tighten to synchronous replication and pay write latency. Lag is not a bug in this pattern; it is the price of async replication, and hiding it is an application-level decision.

### 8.4 Pattern 4 — Multi-Primary Replication (Ring)

**Trigger symptom:** single primary cannot absorb all writes; every replica is read-only.

**What to do:** let **every machine accept writes** as well as serve reads. LEC-19 describes the configuration as a logical circular ring: write to any node, it propagates around the ring to the others; a read is answered by whichever node replies to the broadcast first.

```text
        ┌─── write/replicate ───┐
        ▼                       │
   ┌─────────┐   ring    ┌─────────┐
   │ NODE A  │◀─────────▶│ NODE B  │
   │ (primary│           │ (primary│
   │  too)   │           │  too)   │
   └─────────┘           └─────────┘
   Write to A or B; each replicates to the other. Read from either.
```

**New problem:** growth to 5 more cities, ~50 requests/second across all nodes, and the system is "in pain again" — now the pain is *coordination*: concurrent writes to the same record on different primaries conflict; "first reply wins" reads can return stale or divergent values; ordering and conflict resolution across a ring get harder with every node. → Pattern 5 (shrink what each write-set touches).

> **Accuracy correction to the source's Pattern 4 sketch:** "read data from any node that replies to the broadcast first" is a simplification. A first-reply read in a multi-primary ring can return a value that a concurrent write elsewhere is about to overwrite, and two primaries writing the same row concurrently produce a conflict someone must resolve (last-writer-wins, version vectors, application merge). Real multi-primary systems (e.g. Galera-style synchronous replication, or AP stores with LWW/CRDT merge) all carry an explicit conflict story. In interviews: state the ring idea, then immediately add "…and now you must define conflict resolution and write ordering, which is the actual hard part."

### 8.5 Pattern 5 — Partition by Functionality (Database-per-Function)

**Trigger symptom:** one logical database serves every kind of data — bookings, locations, riders, payments — and every function contends in one write-set and one schema.

**What to do:** split data **by functionality** into separate databases/schemas, each with its own primary–replica (or multi-primary) setup:

```text
┌───────────────────┐  ┌───────────────────┐  ┌───────────────────┐
│ BOOKINGS DB       │  │ LOCATIONS DB      │  │ RIDERS/PAYMENTS DB│
│ (primary+replica) │  │ (primary+replica) │  │ (primary+replica) │
└───────────────────┘  └───────────────────┘  └───────────────────┘
   trips, bookings        zones, geofences,       profiles,
                          city polygons           payment tokens

Request needing all three ──▶ app calls three DBs ──▶ joins results in app code.
```

Stepped request — "show trip #8812 with pickup zone name and rider's preferred car type":

```text
1. Bookings DB   ──▶ trip 8812: rider 42, zone Z-17, fare …
2. Locations DB  ──▶ zone Z-17: "Airport Road" …
3. Riders DB     ──▶ rider 42: preferred_car_type = 'Sedan' …
4. APP joins the three results on zone_id / rider_id and renders one page.
   The database no longer joins across functions — the backend owns it.
```

**Gains:** each database scales and is operated independently; location data (read-heavy, changes rarely) no longer contends with booking writes; schema changes in one function don't touch the others.

**New problems:** cross-function joins and multi-database transactions are now the application's problem (no FKs across DBs, no atomic "book trip + debit wallet" spanning two stores without a saga/outbox design); every cross-function screen pays multiple round trips (step 4 above). And the moment you enter a new *country*, functions themselves need geographic presence. → Pattern 6.

### 8.6 Pattern 6 — Horizontal Scale-Out / Sharding

**Trigger symptom:** even split by function, a single-function database (bookings) outgrows one machine per function — write volume across many cities exceeds any one node.

**What to do:** shard the bookings data itself (§5): many machines, **same schema**, each holding a **part of the rows**, chosen by shard key with data locality (e.g. city). LEC-19's scale: ~50 machines. Each shard machine can carry its own replicas for failure recovery — sharding for capacity *plus* replication per shard for availability (§5.3 caveat made concrete).

```text
Bookings DB, sharded by city_id:
  Shard 0 (Pune, …)      Shard 1 (Indore, Nagpur, …)   Shard 2 (Surat, …)
  each ──▶ own replica(s) for failover
Router hashes city_id ──▶ correct shard ──▶ locality: a city's data+replicas
                                              sit within one region.
```

Stepped write/read with locality:

```text
Book trip in Pune ──▶ router hash('Pune') ──▶ Shard 0 INSERT (+its replica)
Rider sees Pune history ──▶ Shard 0 (same node that wrote it — no cross-shard hop)
Global "trips today" ──▶ scatter-gather across all shards (§6) — the known tax.
```

**New problem:** "scaling across continents" — shards and their users now sit oceans apart; a Pune rider's request served from another continent pays intercontinental latency on every hop, and router-to-shard traffic crosses the expensive slow links. → Pattern 7.

> **Interview weighting:** sharding is deliberately last-but-one in the ladder because it is, in LEC-19's words, "generally hard to apply." Reaching it only when measured write volume defeats every cheaper pattern — and being able to say *which* cheaper patterns you exhausted — is the judgement interviewers are hiring for.

### 8.7 Pattern 7 — Datacentre-Wise Partitioning

**Trigger symptom:** sharded system operates across continents; request latency is dominated by geographic distance (light-speed floor: cross-continent round trips are tens to hundreds of ms — no query optimisation fixes physics).

**What to do:** partition **by datacentre/region** and distribute traffic accordingly: each region serves its local users from local shards; enable **cross-datacentre replication** so regions hold copies of each other's data for disaster recovery.

```text
Region EU ── serves EU riders from EU shards ──┐
Region IN ── serves IN riders from IN shards ──┼─ cross-DC replication ─▶
Region US ── serves US riders from US shards ──┘   (each region can also
                                                     fail over / recover from peers)
User in IN ──▶ IN datacentre (local, low latency) ──▶ its shard ──▶ ~ms
User in IN during IN outage ──▶ traffic rerouted to replica region (minutes, not data loss)
```

**Gains:** latency becomes local; a region failure degrades service instead of ending it; capacity scales by adding regions.

**New problems (beyond the lecture's "plan for an IPO"):** cross-region replication lag and consistency become user-visible (a booking made in one region may not exist in another for seconds — Pattern 3's lag problem, now planetary); data-residency/privacy rules may *require* region-pinned data; split-brain during partitions needs the quorum/fencing story from [06. NoSQL, CAP & Choosing a Database](./06-nosql-cap-theorem-and-choosing-a-database.md). Availability is greatly improved, never absolute — "this always maintains availability" would be the oversimplification to correct aloud.

### 8.8 Master Table — Symptom → Pattern → New Problem

| # | Trigger symptom (measured) | Pattern applied | New problem it creates → next trigger |
|---|---|---|---|
| 1 | Latency at ~30 bookings/min; slow queries, connect overhead, deadlocks from contention | Query optimisation + indexes, **connection pooling**, cache non-dynamic data, add redundancy (replicas/backups) | One small machine's CPU/IO ceiling; hit at ~100/min after a new city → Pattern 2 |
| 2 | Tuned small machine saturated | **Vertical scale-up**: RAM ×2, SSD ×3, bigger instance | Superlinear cost + hard ceiling; one box still takes all reads+writes at ~300/min → Pattern 3 |
| 3 | Primary saturated by reads+writes | **CQRS-style read/write split:** writes→primary, reads→replicas | Writes still single-homed (saturates next); **replication lag** → stale reads (own booking invisible) → Pattern 4 |
| 4 | Single primary cannot absorb writes | **Multi-primary ring:** any node writes+reads, replicates around the ring | Concurrent-write conflicts, ordering, stale first-reply reads; pain at ~50 req/s → Pattern 5 |
| 5 | All functions share one DB/write-set | **Partition by functionality:** separate DBs per function, app-side joins | No cross-DB joins/transactions; per-function DBs still single-homed; entering a new country → Pattern 6 |
| 6 | One function's write volume exceeds one node | **Horizontal scale-out/sharding:** same schema × many machines, shard key + routing, per-shard replicas | Cross-continent shards → latency; scatter-gather tax on global queries → Pattern 7 |
| 7 | Cross-continent request latency | **Datacentre-wise partition + cross-DC replication**, traffic pinned to local DC | Cross-region lag/consistency, residency rules, partition behaviour — an operations discipline, not a product feature |

How to use this table in an interview: narrate top-to-bottom, name the *measured symptom* before each pattern, and end each rung with its created problem. Interviewers probe exactly that seam ("and what breaks next?").

---

## 9. Decision Guide — Which Lever, In What Order

```text
System slowing down?
│
├─ 1. MEASURE: slow-query log? lock waits? CPU? IO? pool exhaustion? replica lag?
│     (Without this, every choice below is a guess.)
├─ 2. Query optimisation + indexes + connection pooling + cache non-dynamic reads (§8.1)
│     ── fixes most "suddenly slow" cases; zero architectural change.
├─ 3. Bigger instance (scale up, §8.2) ── while cost/ceiling allow.
├─ 4. Read/write split + replicas (Pattern 3) ── when reads dominate and staleness is tolerable.
├─ 5. Multi-primary (Pattern 4) ── only with an explicit conflict-resolution story.
├─ 6. Split by functionality (Pattern 5) ── when functions scale/change independently.
├─ 7. Shard (Pattern 6) ── when one function's rows/writes exceed one node AND
│     the dominant query aligns with a shard key you can commit to.
└─ 8. Region-partition (Pattern 7) ── when geography itself is the latency.
```

Two anti-patterns this order prevents:

- **Sharding a toddler:** introducing shards when an index would have fixed it — you pay scatter-gather, re-sharding risk, and cross-shard joins forever for a problem Pattern 1 solved.
- **Scaling up past the ceiling in denial:** refusing Pattern 3+ while buying ever-larger boxes — cost curves and the hard ceiling (§7) punish this on a predictable schedule.

Choosing *between* partition shapes, one more time, compactly:

| Question | Points to |
|---|---|
| "Does the bottleneck need *more machines*, or just smaller/safer pieces?" | Just pieces → single-server horizontal partitions (by month/tenant) or vertical split (hot/cold columns) |
| "Can every hot query name a shard key (tenant/city/user)?" | Yes → sharding viable. No → sharding will scatter-gather your hot path; fix access patterns or export analytics instead |
| "Must writes be strongly consistent across all data?" | Yes → minimise distribution (single primary, Pattern ≤3); distribution across primaries/regions trades this away |
| "Is latency geographic?" | Yes → Pattern 7; no query or shard trick beats distance |

---

## 10. Mistakes Students Make & How Interviewers Probe Deeper

1. **Defining sharding as "splitting the database."** Missing the routing layer and same-schema-disjoint-rows precision (§5.1). Follow-up: *"How does a request find its shard?"* — if routing isn't automatic in your answer, you haven't described sharding.
2. **Partitioning/sharding as the first response to slowness.** Skips measurement and Patterns 1–2 (§9). Probing question: *"It's slow today. What's your first move?"* (Measure; indexes; pool.)
3. **Claiming sharding = availability.** §5.3: unreplicated shards shrink the failure domain per slice but multiply the number of ways to lose data. Backup/replica per shard is the missing half of the sentence.
4. **Confusing CQRS with read replicas.** §7: replicas-for-reads is primary–replica replication; strict CQRS separates read/write *models*. Saying them interchangeably invites a follow-up you can't answer.
5. **Broadcast-read multi-primary hand-wave.** "Any node replies first" without conflict resolution (§8.4) reads as not having thought about concurrent writes — the exact case that wakes systems up at 3 a.m.
6. **Monotonic shard key.** Timestamps/autoincrement → one hot shard takes the write growth (§5.2). Interviewers ask this directly: *"How do you shard an events table?"*
7. **"We shard, so analytics is solved."** Exactly backwards (§6): global analytics is what sharding makes expensive; warehouse export is the usual answer.
8. **Reciting the ladder as mandatory order.** §8 is a heuristic driven by measured symptoms. A write-dominated system may need Pattern 6 while barely touching Pattern 4; a read-dominated one may live happily at Pattern 3 forever.

Follow-up staircase to expect:

```text
"System is slow — how do you scale the database?"
 └─► "What breaks first as traffic grows 10×?"            (measurement, §9 step 1)
      └─► "Reads are 20× writes. Still one primary?"      (Pattern 3 + lag story, §8.3)
           └─► "Users don't see their own booking. Fix?" (read-your-writes / primary read)
                └─► "Writes now saturate. Shard how?"     (key choice, §5.2; scatter-gather, §6)
                     └─► "Users in another continent complain." (Pattern 7, §8.7)
```

> **⚠️ Trap — partition vs shard vs replicate:** replication makes *copies of the same rows* on multiple nodes (capacity for reads, resilience); partitioning/sharding puts *different rows* on different nodes (capacity overall). Confusing "we added replicas" with "we scaled writes" is the single most common error in this topic — Pattern 3 fixes reads only, and saying so unprompted is a strong interview move.

---

## Interview Q&A

**Q1. What is partitioning, and how does it differ from sharding?**
Partitioning slices a dataset into smaller, separately managed pieces — vertically by columns or horizontally by rows; pieces may live inside one server. Sharding is the distributed implementation of horizontal partitioning: disjoint row subsets on different machines, same schema on each, plus a routing layer that sends each request to the shard holding its key. Partitioning within one node buys manageability and pruning; sharding additionally buys capacity beyond one node, at the cost of routing, cross-shard operations, and re-sharding.

**Q2. Vertical vs horizontal partitioning — when each?**
Vertical slices columns (PK + column subset per piece): reassembling a row needs a join across pieces, so it fits hot/cold or sensitive-column separation, and it does not spread row volume. Horizontal slices rows (whole tuples per piece): keyed queries touch one piece, unkeyed queries touch all — so it fits datasets whose dominant queries align with a row key (time, tenant, city) and is the basis for scale-out.

**Q3. When should you partition a database?**
When measured limits bite: the dataset is too large for one-unit operations (backup, index rebuild, retention), or request volume makes single-server response times unacceptable — and cheaper levers (query optimisation, pooling, caching, scale-up, replicas) are exhausted. Benefits to cite with mechanisms: parallelism, pruning-driven performance, bounded maintenance/availability blast radius, manageable slices, and potentially cheaper commodity scale-out than top-end scale-up hardware.

**Q4. What is a distributed database?**
A single logical database physically spread across multiple servers interconnected by a network, produced by partitioning/sharding (and clustering). Applications see one logical dataset; under the hood, placement, routing, replication, and coordination decide which node answers — and how visible the distribution becomes under failure and cross-node queries.

**Q5. What is the scatter-gather problem?**
A query that carries no shard key cannot be routed to one shard, so the router scatters it to all shards, each returns a partial result, and the router gathers and merges them. Cost multiplies by shard count, and operations like global `ORDER BY`/`LIMIT` need per-shard partial work first. Example: "total trips today" over city-sharded data, or "driver 7's trips" when shards are keyed by city (§6). This is why sharding suits keyed OLTP lookups and punishes whole-dataset analytics.

**Q6. Walk me through scaling a database step by step.**
Start from the cab-booking ladder (§8): (1) optimise queries, add a connection pool, cache non-dynamic data, add redundancy; (2) scale up the instance while cost allows; (3) split reads to replicas, writes to primary (CQRS-style/read–write split) — accepting replication lag; (4) multi-primary ring so any node writes — accepting conflict-resolution duty; (5) partition by functionality into separate DBs, joining in the app; (6) shard rows across many same-schema machines with a routing layer and per-shard replicas; (7) partition by datacentre with cross-region replication when geography dominates latency. Name the symptom and the new problem at every rung.

**Q7. Explain CQRS in the scaling context — and the precision caveat.**
In LEC-19's usage: separate the write path (commands → primary) from the read path (queries → replicas), so read volume scales without burdening the writer — at the price of replication lag, e.g. users not seeing their own just-booked trip on a replica. Precision caveat: strictly, CQRS separates read and write *data models* (often different stores synchronised from the write model); merely routing reads to replicas is primary–replica replication. Naming both usages is the safe, correct answer.

**Q8. What is a connection pool, and what does it not fix?**
A pool keeps reusable DB connections in the app; threads borrow, run queries, and return connections instead of paying connect/auth setup per request. It removes per-request connection overhead and bounds concurrent DB sessions. It does not add database throughput: if the DB itself is CPU/IO-saturated, a bigger pool just queues more work at the same ceiling — and an oversized pool can actively harm the DB via contention.

**Q9. Sharding pros and cons — one breath each.**
Pros: storage and write capacity scale with nodes; with per-shard replication, failure blast radius shrinks to one shard. Cons: you must build/run the routing layer and partition mapping; data/travel skew forces painful re-sharding; cross-shard joins/transactions and global analytics degrade into scatter-gather. Shard-key choice commits you to one dominant access pattern.

**Q10. Why not shard immediately when traffic grows?**
Because every rung below sharding is cheaper, reversible, and preserves joins/transactions/strong consistency, while sharding is hard to reverse (re-sharding live data, §5.4) and taxes exactly the queries you didn't shard by. The ladder (§8.8) exists so the sharding decision is forced by a measured symptom — a function's rows/writes exceeding one node with a committable shard key — not by fashion or anxiety.

---

## Self-Check (cover and recall)

- [ ] I can define partitioning generally, and state why "slices on separate servers" is only the distributed case (§1).
- [ ] I can draw vertical (column) vs horizontal (row) partitioning on `riders`/`bookings`, including the join cost of vertical and the pruning rule of horizontal (§2).
- [ ] I can name the triggers (dataset size, request volume/latency) and the five advantages with mechanisms, including the cost caveat (§3).
- [ ] I can define distributed database in one sentence and unpack "single logical database" (§4).
- [ ] I can define sharding as horizontal partitioning + routing layer, same schema/disjoint rows, and walk a hash-routed write/read (§5.1–§5.2).
- [ ] I can compare hash/range/list shard keys, and name the hot-shard failure from monotonic keys (§5.2).
- [ ] I can state sharding's pros/cons, including why availability needs per-shard replication, and explain re-sharding/rebalancing + consistent hashing or virtual shards (§5.3–§5.4).
- [ ] I can explain scatter-gather with the "trips today" and mis-keyed driver examples, and the analytics consequence (§6).
- [ ] I can define scale-up, scale-out, connection pool, cache, redundancy, replication, CQRS (strict vs loose), locality, hot shard — with one watch-out each (§7).
- [ ] I can narrate the cab-booking ladder Patterns 1–7: trigger numbers, the change, and the new problem each creates (§8).
- [ ] I can reproduce the symptom → pattern → new-problem master table from memory (§8.8).
- [ ] I can run the decision algorithm in order and argue why sharding is near-last (§9), and distinguish replicate vs shard vs partition on sight (§10).
