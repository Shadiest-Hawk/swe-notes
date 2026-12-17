# 06. NoSQL, CAP & Choosing a Database

> Based on LEC-15 and LEC-20 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf)

> **Interview TL;DR:** NoSQL (“not only SQL”) is not “anti-SQL” or “no transactions” — it is a family of non-tabular databases that trade a fixed relational schema and server-enforced joins for flexible data models, horizontal scaling, and tunable consistency. Pick the model that matches your dominant access pattern: PostgreSQL for billing/ledger correctness, Redis for OTPs/sessions/rate limits and shopping carts, MongoDB for variable documents such as product/content records and order logs, Cassandra-style wide columns for huge write-heavy event streams, and a graph DB for relationship traversals like fraud rings. CAP does not mean “pick any 2 of 3” — in a distributed system partitions happen, so during a partition you choose consistency or availability; PACELC adds that even without a partition you often trade latency for consistency.

---

## 1. Why NoSQL Exists — From First Principles

Think of an RDBMS like a well-organised office filing cabinet: every form has fixed fields, copies live in exactly one place, and a clerk (the DBMS) checks cross-references before filing. That discipline is brilliant when correctness matters and relationships are complex.

At web scale, three pressures break that cabinet:

1. **Volume/velocity:** millions of events per minute (order events, clicks, login/OTP attempts) need cheap appends across many machines, not one ever-bigger server.
2. **Varying shape:** a product record, a user profile, and a device log do not share one tidy schema; forcing them into wide nullable tables or constant migrations hurts.
3. **Access pattern is known and narrow:** “get session by token”, “get events for tenant X since 10:00”, “neighbours of this account” — an optimised lookup beats a general-purpose join engine.

> **5-line RDBMS refresher (you already know this):** relational DBs store normalised tables, enforce schema + FK/UNIQUE/CHECK constraints, query with joins, and guarantee ACID transactions (atomic multi-row updates, isolation, durability). PostgreSQL/MySQL are superb there. NoSQL usually relaxes *where* the schema/consistency is enforced (often in application code) — it does not repeal correctness.

**Precise definition:** “NoSQL” is an umbrella, not one technology. It usually means *non-relational data models* optimised for specific access patterns and horizontal scale-out. The four classic families are key-value, document, wide-column, and graph (§2). Modern systems blur lines: PostgreSQL has JSONB + indexes; MongoDB has transactions; Redis has modules; DynamoDB has PartiQL-ish queries. Interviewers reward that nuance over the textbook slogan.

### 1.1 History — Why NoSQL Emerged in the Late 2000s (LEC-15)

Step through the source's causal chain, because “what changed?” is a common follow-up:

```text
1. Storage got dramatically cheaper (late 2000s)
   ──▶ a complex, duplication-avoiding data model was no longer needed
       just to save disk; developers were becoming the costly part.
2. Data became more unstructured / semi-structured
   ──▶ defining a perfect schema in advance got expensive and brittle.
3. Requirements changed fast (agile iteration, DevOps)
   ──▶ teams needed to change the whole stack quickly, down to the DB.
4. Cloud computing rose
   ──▶ data had to spread across machines/regions: resilient, scale-out
       (not scale-up), and geo-placed — e.g. MongoDB-style replica sets.
Result: optimise for developer productivity + flexible schema + horizontal
scaling, and accept redundancy / weaker general guarantees in exchange.
```

That history also explains the feature list interviewers expect from LEC-15: **flexible schema** (change shape without a huge migration), **schema-free/flexible structures** that adjust dynamically, **big-data volume**, mostly **open-source** systems with **horizontal scaling capability**, and data simply stored in a format other than relational tables.

### 1.2 Advantages and “When to Use NoSQL?” (LEC-15)

| Advantage / trigger | Mechanism in one breath | Price attached |
|---|---|---|
| Flexible schema | Add fields per document/row; no upfront perfect schema needed | App must validate shape (§2.2) |
| Horizontal scaling | Sharding or replica sets add nodes to share load; collections are self-contained, so no cross-node joins gate every query | Cross-shard queries/transactions get hard (§4) |
| High availability | Auto-replication: if a server fails, read the replicated copy elsewhere | Replication lag / stale reads (§5) |
| Easy, fast insert + read of one entity | Data accessed together is stored together; one fetch, usually no joins | Updates/deletes of duplicated data are costly (§3) |
| Caching | Key-value stores serve hot lookups with TTL (§2.1) | Eviction/persistence must be configured deliberately |
| Cloud / scale-out fit | Distribute across servers/regions, geo-place data | You now own partitions — CAP (§6) |

**When to use NoSQL (LEC-15 checklist):** fast-paced agile development; structured *and* semi-structured data; huge volumes; a scale-out requirement; modern paradigms such as microservices and real-time streaming. If none of those forces is present and invariants span rows, start relational (§7).

### 1.3 The Two Classic Misconceptions (LEC-15) — Mirror These Points

> **Misconception 1 — “Relationship data is best suited only to relational databases.”**
> Wrong as stated. NoSQL stores relationship data *differently*, not *not at all*: related data can be nested/embedded in one structure, and many modellers find that easier than splitting one aggregate across tables and re-joining it. The honest trade is joins-at-read-time (relational) vs duplication-and-care-at-write-time (embedded NoSQL) — §3 works that trade row by row. Graph stores (§2.4) go further and make the links themselves first-class.

> **Misconception 2 — “NoSQL databases don't support ACID transactions.”**
> Wrong as a blanket claim. Some NoSQL databases — MongoDB is the named example — do support ACID transactions (multi-document transactions since 4.0/4.2, §6). The accurate statement is *uneven* support: guarantees vary by family/product, often cost performance or restrict the shape of transaction, and several stores still lack general constraints (§7). Never answer “no ACID” or “full ACID everywhere” — name the product and the scope.

Two further corrections this note keeps (labelled corrections, §6): “NoSQL = no transactions” is outdated, and “schema-free” really means the schema is flexible/enforced late, not absent (§2.2). A third trap to avoid in the other direction: LEC-15's own table says “ACID: not supported, except in DB like MongoDB” — quote that *exception-and-scope* form, not the slogan.

### 1.4 Disadvantages to State Out Loud (LEC-15)

1. **Data redundancy:** query-shaped models duplicate data and can be larger than a normalised SQL store. Cheap storage and compression make this a *minor* drawback in many systems — but the update burden (§3) is real.
2. **Costly update & delete:** one fact copied into many documents/partitions must be fixed in every copy (or designed to be immutable per event).
3. **One model rarely fits every need:** e.g. a graph store is excellent for relationship analysis but poor at everyday range retrieval; consider whether a general-purpose document store (MongoDB) covers more of the workload.
4. **No general ACID / consistency constraints:** in general (MongoDB-style exceptions aside, §1.3) cross-record invariants and entry constraints such as FK/CHECK are not enforced by the store — the application owns them.

---

## 2. The Four NoSQL Families

| Family | Unit of storage | Optimised for | Canonical examples | Typical weakness |
|---|---|---|---|---|
| Key-value | `key -> value` (string/hash/list/set…) | O(1) lookup, TTL expiry, counters | Redis, Memcached, DynamoDB (also key-value core) | No rich ad-hoc queries/joins; scan everything to find patterns |
| Document | JSON/BSON document with nested fields/arrays | Fetching one aggregate in one read; evolving/variable shape | MongoDB, Couchbase, Firestore | Cross-document joins/transactions costly; duplication if denormalised badly |
| Wide-column | Partition key → sorted clustering rows → columns (Cassandra/CQL model) | Massive write throughput, time-series/event logs, per-partition scans | Cassandra, ScyllaDB, HBase, DynamoDB (model overlaps) | Queries must be designed upfront (query-driven modelling); no ad-hoc joins |
| Graph | Nodes + labelled, directed edges with properties | Traversals: friends-of-friends, paths, rings | Neo4j, Amazon Neptune, JanusGraph | Poor for bulk analytics/aggregates; small tabular scans use the wrong tool |

### 2.1 Key-Value — Redis for OTPs, Sessions, Rate Limits, Carts

**Intuition:** a labelled jar shelf — you know the label (`otp:<phone>`), you grab the jar. You never ask “show me all jars whose contents start with 4”. In its simplest form this is a relational table with only two columns (key, value) — but persisted and managed by a DBMS, with compact indexes for constant-time lookup by key. The value can be a string, number, or complex object (Redis hashes/lists/sets, §sketch below).

**Source use cases (LEC-15):** shopping carts, user preferences and profiles; real-time random access (e.g. session attributes in an online/gaming/finance app); caching frequently accessed data or configuration by key; any app designed on simple key-based queries. Examples named there: Redis, DynamoDB, Oracle NoSQL, and MongoDB's key-value mode.

Sketch (Redis data types beyond plain strings matter):

```text
"otp:9876543210"        -> "482913"          TTL 300s (5 min), single-use
"otp_attempts:9876543210" -> 2             TTL 300s, INCR atomically
"session:eyJhbGciOi…"   -> { user_id: 42, role: "customer" }  TTL 30 min
"cart:user:42"          -> { items: [...], updatedAt: … }   (shopping cart, LEC-15 case)
"ratelimit:user:42:api:2026-12-18T10:00" -> 18453   (INCR, expires each minute)
"config:theme"          -> cached config value for key-based lookup
```

Worked OTP flow, row by row:

```text
1. POST /otp/request phone=9876543210
2. code = random 6 digits
3. SET otp:9876543210 482913 EX 300 NX     -- NX: don't overwrite a live OTP
   SET otp_attempts:9876543210 0 EX 300
4. POST /otp/verify code=482913
5. attempts = INCR otp_attempts:9876543210   -- atomic: race-safe
6. if attempts > 5: DEL otp ticket, reject (brute-force guard)
7. if GET otp:9876543210 == submitted: DEL otp key (single-use), issue session
```

Why Redis wins here: in-memory O(1), built-in TTL expiry (no cron cleanup job), atomic `INCR`/`SET NX` primitives. Why it is **not** your billing ledger: (a) default Redis is a cache — confirm persistence (`appendonly` / AOF, replication) before trusting it as system of record; (b) eviction policy (`maxmemory-policy`) can silently drop keys under memory pressure; (c) it is single-threaded per shard for commands (pipelining/clustering is the scaling story). Saying “Redis = cache only” is also wrong — it is often used as a primary store for ephemeral state.

> **Trap:** using `GET` then `SET` in application code for the attempts counter is a race (two concurrent verifies both read 2, both write 3). One atomic `INCR` fixes it. Interviewers love probing this.

### 2.2 Document — MongoDB for Product/Content Records & Order Logs

**Intuition:** a folder per entity — everything you need to render/process that entity travels together, nested the way the app uses it. Each document is JSON-like field/value pairs whose values may be strings, numbers, booleans, arrays, or nested objects.

**Source use cases (LEC-15):** e-commerce platforms, trading platforms, and mobile-app backends — workloads where one aggregate (a product, an order, a profile) is fetched whole and evolves. Examples named there: MongoDB, CouchDB. (Source note, scoped correctly: document stores *such as MongoDB* support ACID transactions — §1.3/§6 — not that every document store gives full relational ACID for free.)

```json
// one MongoDB document: a generic content template (e.g. an order-confirmation email)
{
  "_id": "tpl_order_confirm_v3",
  "kind": "email",
  "subject": "Your order {{orderId}} is confirmed",
  "body": "Hi {{name}}, thanks for your order. Delivery slot: {{slot}}.",
  "variables": ["name", "orderId", "slot"],
  "locale": "en-GB",
  "status": "approved",
  "createdAt": "2026-12-18T09:00:00Z"
}
```

```json
// order-tracking document — nested carrier/tracking response kept as-is
{
  "_id": "ord_9f31",
  "customerId": "cust_42",
  "status": "OUT_FOR_DELIVERY",
  "carrier": { "name": "illustrative-carrier", "ref": "C-8812", "etaMinutes": 35 },
  "items": [ { "sku": "BOOK-101", "qty": 2 }, { "sku": "PEN-7", "qty": 1 } ],
  "events": [ { "at": "…09:00:04Z", "note": "picked up" } ],
  "createdAt": "2026-12-18T09:00:03Z"
}
```

**Step-through — relational vs document for the same read** (“render the confirmation template”):

```text
Relational (normalised):  templates JOIN template_versions JOIN template_variables ...
                          = several joins + rows assembled in app
Document:                 db.templates.findOne({_id:"tpl_order_confirm_v3"}) = 1 document, ready to render
Cost of the win:          if shared copy (e.g. brand name) changes, duplicated copies in docs must be updated;
                          cross-template analytics ("count variables per template") needs aggregation pipelines
```

Rule behind the win/faster reads (LEC-15): data accessed together is stored together, so a single-object read usually needs no joins — and join cost grows with table size, which is why this shape wins for whole-aggregate reads. The same duplication is why updates are the costly side (§1.4, §3).

“Schema-less” is a misnomer worth correcting out loud: MongoDB has **flexible schema per collection**, and you *should* add JSON-schema validation (`$jsonSchema`) for fields you depend on. Unvalidated flexibility becomes “schema-on-read chaos” in production — every consumer must defensively handle every shape. Relational schema ≠ bad; it is enforcement moved from DB to app/team discipline.

### 2.3 Wide-Column — Cassandra-Style High-Write Event Logs

**Intuition:** sorted logbooks by tenant. All pages for tenant T-17 sit on the same shelf, pre-sorted by time, so “tenant’s events in the last hour” is one shelf grab — never a hunt across the library.

Cassandra models data **query-first**. Sketch (CQL-flavoured) — an e-commerce/ride events log:

```sql
-- Illustrative Cassandra CQL (not standard SQL — note the design is the point)
CREATE TABLE order_events (
    shop_id     text,
    event_day   text,          -- partition bucket: avoids one giant partition
    event_ts    timestamp,     -- clustering column: rows pre-sorted within partition
    order_id    uuid,
    event_type  text,          -- PLACED / PAID / SHIPPED / DELIVERED
    status_code int,
    PRIMARY KEY ((shop_id, event_day), event_ts, order_id)
);
```

Step-through insert + query:

```text
INSERT (S-7, 2026-12-18, 10:00:01, ord_1, PLACED)    -> routed by hash(shop_id,day) to a partition
INSERT (S-7, 2026-12-18, 10:00:02, ord_1, PAID)       -> same partition, sorted after 10:00:01
SELECT … WHERE shop_id='S-7' AND event_day='2026-12-18'
       AND event_ts >= '10:00:00'                     -> scans ONLY that partition, already time-ordered
SELECT … WHERE event_type='FAILED'  (no shop)         -> full scan / rejected: design a second table instead
```

That last line is the key lesson: in wide-column stores you **denormalise per query** — e.g. a separate `failed_events` table pre-bucketed by reason code — because the DB will not do ad-hoc joins/scans for you. Writes are cheap (LSM-tree, append-oriented, no B-tree hotspot on a single PK), which is why this family fits order/status event streams, clickstreams, IoT telemetry. Reads of arbitrary shapes and strong multi-row transactions are the price.

> **Correction to the source's conflation (labelled):** LEC-15 describes column storage (each column's values stored together; read only needed columns; same-type compression; fast column aggregates; analytics) and names Cassandra, RedShift, Snowflake together. Those are two related-but-different ideas: **columnar OLAP stores** (Redshift/Snowflake-style — scan a few columns over history, §9) vs **wide-column operational stores** (Cassandra/HBase — partition key + sorted clustering rows + dynamic columns, huge write throughput). Say both, name which you mean; interviewers probe exactly this blur.

### 2.4 Graph — Fraud Rings & Relationship Traversals

**Intuition:** a pin-board with string between related photos. “Who is connected to this number, within 2 hops, via a shared device?” is a board question, not a spreadsheet question.

```text
(phone:+91-98…) ──USED_DEVICE──▶ (device:D-551) ◀──USED_DEVICE── (account:A-77)
      │                                  │
      └──SENT_TO──▶ (phone:+91-97…)      └──REGISTERED_IP──▶ (ip:203.0.113.9) ◀── (account:A-91)
```

```cypher
-- Neo4j/Cypher sketch (illustrative): accounts sharing a device/IP within 2 hops of a flagged phone
MATCH (p:Phone {number: $number})-[*1..2]-(a:Account)
RETURN DISTINCT a ORDER BY a.id;
```

In SQL you *can* do this with recursive CTEs (§ relational self-joins), and for small shallow graphs you should — PostgreSQL recursive CTEs handle many cases. Graph DBs earn their keep when traversals are deep/high-fan-out and index-free adjacency (each node points directly to its neighbours) beats join-after-join.

**Source framing (LEC-15):** in a graph DB the connections are *first-class, stored directly* (link/relationship), whereas in a relational DB links are *implied* and reconstructed from join keys — that is the overhead a graph store removes for traversal-heavy queries. Use cases named there: fraud detection, social networks, knowledge graphs. And its caveat, worth quoting: very few business systems survive on graph queries alone, so graph DBs are **usually run alongside** more traditional databases — a traversal index beside a system of record, not instead of one (§1.4, point 3).

---

## 3. Embedding vs Referencing; Denormalisation Is a Trade, Not a Sin

Relational normalisation stores each fact once and reconstructs context with joins. NoSQL document/wide-column stores often **embed/duplicate** context with the aggregate you fetch.

```text
                 Normalised (write-optimised, read = joins)      Embedded (read = 1 fetch, write = fix copies)
Order fetch:     orders JOIN customers JOIN items ... (3-4 joins) 1 order document read
Rename shop:     UPDATE shops SET name=…  (1 row)                  UPDATE every doc embedding shop name (or don't embed it)
Analytics:       easy GROUP BY over clean tables                  aggregation pipelines / duplicate data to reconcile
```

Rule an interviewer respects: **duplicate only data that (a) you read together, (b) changes rarely or is immutable-by-event** (an order event's timestamp/status snapshot), and **reference** hot mutable facts (balance, shop/customer name). Unbounded arrays (embedding an ever-growing event list inside one document) and hot documents everyone updates are classic production traps. This is also LEC-15's redundancy disadvantage (§1.4) made concrete: the store is query-shaped, not duplication-shaped, and updates/deletes pay for every copy.

---

## 4. Scaling: Vertical vs Horizontal, Replication, Sharding

**Vertical scaling (scale up):** bigger instance — more CPU/RAM, faster disk. Simple, keeps single-node ACID/joins, but hits a ceiling, costs grow non-linearly, and the bigger box is still one failure domain/downtime risk during resize. Fine until it isn’t.

**Horizontal scaling (scale out):** more commodity nodes behind the workload. Necessary for write volume beyond one box, but you now own distribution problems: partitioning, replication lag, partial failures (§5–§6).

**Replication (copies for availability/read scale):** one primary accepts writes, replicas copy them (async/sync, §5). Buys: read throughput (read from replicas), failover (promote a replica), geographic copies. Costs: lag → stale reads; failover complexity; sync replication costs latency/availability.

```text
                 writes                async replication (lag ~ms–s)
APP ──────────────────────────▶ PRIMARY ───────────────▶ REPLICA-1 (reads / failover cand.)
  │                               │  └──────────────────▶ REPLICA-2 (reads / DR copy)
  └── reads (choice: primary = freshest, replica = scalable but maybe stale, §5)
FAILOVER (primary dies):  detect (heartbeats/election) ──▶ promote REPLICA-1 ──▶ clients reconnect
                          writes ACKed on old primary but not yet replicated may be LOST
                          unless replication was synchronous (sync = latency/availability cost, §6 PACELC)
```

Failover questions interviewers add: *How do you avoid two primaries both accepting writes (split-brain)?* — fencing/epoch terms in elections, a quorum/consensus component (ZooKeeper/etcd-style) or majority election; the isolated old primary must step down, however healthy it feels. *How do clients find the new primary?* — DNS/VIP/proxy/service discovery, connection retry with backoff; database failover is a system behaviour, not a magic button.

**Sharding/partitioning (split the data itself):** rows split across nodes by a **shard/partition key** — hash (even spread, scatter for range queries) or range (localised ranges, hotspot risk).

```text
shard key = tenant_id (hash)          compute hash(tenant_id) mod 3
  shard-0: T-1, T-4, T-7 …   shard-1: T-2, T-5 …   shard-2: T-3, T-6 …
Pros: write scale grows with nodes.   Cons: cross-shard JOIN / multi-shard TXN / global ORDER BY
                                      become expensive or need scatter-gather + app merge.
Shard-key choice is destiny: pick the key you query by (tenant_id in a multi-tenant SaaS application),
avoid monotonic keys (timestamps/autoincrement → one hot shard), avoid low-cardinality keys (country → skew).
```

> **Correction to the source table:** “RDBMS = vertical, NoSQL = horizontal” is a tendency, not a law. PostgreSQL/MySQL scale horizontally via read replicas, partitioning, and sharding layers (Vitess, Citus) — with effort. Conversely a single-node Redis/Mongo instance scales vertically like anything. State the tendency, then the nuance.

---

## 5. Consistency Models — Strong, Read-Your-Writes, Eventual

First, disambiguate CAP’s “C” in §6: it means *linearisable* reads (every read sees the latest completed write or an error), which is stronger than familiar transactional “C” (constraints hold). Distributed stores then offer a spectrum:

| Model | Promise | Cost | Example |
|---|---|---|---|
| Strong / linearisable | Read after write completes ⇒ sees it (or error) | Coordination/quorum ⇒ latency, maybe unavailable in partition | CP store read from leader/quorum; single-node PG read |
| Read-your-writes (session/causal-ish) | *You* see your own writes; others may lag | Route your reads to primary / track session token | “I just sent the message — my history shows it sent, even if friend’s replica lags” |
| Bounded staleness | Lag bounded by time/versions | Configurable | Replica ≤ 1s behind |
| Eventual | Replicas converge *if writes stop*; interim reads may be stale | Fastest, most available writes | Cassandra `ONE` consistency, Dynamo-style AP writes |

Stale-read timeline — the picture to draw in an interview:

```text
time ───────────────────────────────────────────────────────────────▶
PRIMARY:    …─[v1]── write v2 (ACK to client) ──────────────────────
REPLICA R1: …── v1 ──────────────── replication lag ────[v2]────────▶
READ on R1: …── reads v1 (STALE) ────────────────────── reads v2 ───▶
            t0          t1            t2 (converged)     t3
```

At `t1` the client was ACKed `v2` yet a read on R1 returns `v1` — legal under eventual consistency, a bug under strong consistency. Fixes, cheapest first: read-your-writes via primary reads for the writer’s session; quorum reads/writes (`W + R > N` over N replicas, e.g. N=3, W=2, R=2 ⇒ overlap guarantees fresh value); synchronous replication.

Cassandra-style tuning knobs make this concrete: consistency level `ONE` (fast, possibly stale) vs `QUORUM` (majority, stronger) vs `ALL` — per-query dial, priced in latency/availability. That dial *is* modern CAP in practice (§6).

**Worked quorum example (N=3 replicas, W+R>N ⇒ fresh read):**

```text
Write with W=2:  PRIMARY(txn) ──▶ R1 ✓ ack   R2 ✓ ack   R3 …lagging
                 commit ACKed to client at 2 acks; R3 still has v1
Read  with R=2:  client asks R1+R2 ──▶ both report v2 (R>=) ──▶ returns v2 ✓
                 client asks R2+R3, R1 down ──▶ R2 says v2, R3 says v1 ──▶ take newest (v2) ✓
                 (2 write-acks + 2 read-acks over 3 nodes ⇒ sets must overlap in >=1 node)
Arithmetic: W=2,R=2,N=3: 2+2=4 > 3 ✓ strongly consistent-ish. W=1,R=1: 1+1=2 < 3 ✗ stale possible.
Price: every op waits for 2 nodes ⇒ higher p99 latency; during a partition one side may lack quorum ⇒ CP behaviour.
```

Dialect note worth one line in an interview: PostgreSQL/MySQL replica reads are typically the `R=1 on a replica` case (async lag) unless you route to the primary or use synchronous commit (`synchronous_commit` in PG trades commit latency for zero-loss failover). The quorum idea is universal; the knob names differ.

---

## 6. CAP Theorem — The Corrected Version (Say This, Not the Poster)

**Poster version (source PDF):** “pick any 2 of Consistency, Availability, Partition tolerance.”

**Correct version:**

- **P is not optional in a distributed system.** Networks partition (cable cuts, AZ failure, GC pause looks like death). You cannot “choose no partitions” — you can only choose a single-node system (giving up distribution, hence effectively CA) or handle partitions when they occur.
- **The tradeoff binds only during a partition.** No partition ⇒ you can have both strong consistency *and* availability. Partition ⇒ each node must either refuse/stall (choose **C**, sacrifice A on the minority side) or answer possibly-stale (choose **A**, sacrifice C).
- **Definitions (Gilbert–Lynch/Brewer):** C ≈ linearisability; A = every request to a live node gets a non-error response; P = system keeps operating despite arbitrary message loss between nodes.

Partition walk-through (draw two datacentres, link cut):

```text
DC-A (primary side)                ✂ link cut ✂                DC-B (isolated side)
honours write v2: balance=900      ──── cannot talk ────        still serves reads:
CP choice: DC-B refuses writes/    (choose C:                   A choice: DC-B answers
  reads or steps down               no stale truth)              "balance=1000" (STALE)
AP choice: both accept writes      ──── link heals ────         reconcile: two v2s! conflict
  balance→900 in A, →800 in B                                     needs merge rule (LWW? app logic?)
```

That reconciliation line is the follow-up interviewers probe: AP systems need a *conflict-resolution story* (last-writer-wins by timestamp, CRDTs, application merge, version vectors). “Eventually consistent” with money is a design smell unless conflicts are impossible by construction (e.g. unique append-only events).

**PACELC (one paragraph, high ROI):** Daniel Abadi’s extension — *if* Partition, choose Availability or Consistency; *Else* (normal operation), choose Latency or Consistency. It explains real engineering: even with no failure, synchronous quorum replication on every write costs cross-region latency, so many systems deliberately run async + eventual in peacetime and only tighten during risk. Drop “PACELC” in an interview and you stand out; be able to unpack the sentence above.

**Classifying real systems honestly (all tunable in production):**

| System | Common label | Nuance to say aloud |
|---|---|---|
| PostgreSQL (single node/cluster primary) | CA-ish / strong | One primary ⇒ strong reads; distribution/replicas reintroduce lag choices |
| MongoDB replica set | CP-leaning | Minority side cannot elect primary ⇒ writes unavailable in partition; tunable read/write concerns soften this |
| Cassandra | AP-leaning | Tunable per query (`ONE`…`QUORUM`/`ALL`); can dial toward C at latency/availability cost |
| DynamoDB | AP-leaning, tunable | Eventually consistent default reads; strong reads available (priced, region-scoped) |
| HBase / ZooKeeper | CP | Panda on consistency; unavailable rather than stale during partition |

> **⚠️ Common interview trap / misconception #1:** “We use a CA database, so CAP doesn’t apply to us.” A single-node DB is trivially “CA” only because it has no partition surface — the moment you replicate across machines/networks, P is in the room. “CA” in a distributed design usually means “we didn’t think about partitions,” which interviewers hear as a red flag.

> **⚠️ Trap #2:** Confusing CAP-C (linearisable reads) with ACID-C (moving between constraint-valid states). A store can satisfy ACID-C on each replica yet return stale reads — that is perfectly consistent with ACID and inconsistent with CAP-C. Name both when probed.

### ACID vs BASE — and “NoSQL = no ACID” Is Outdated

**BASE** (Bornstein): *Basically Available* (system answers despite failures), *Soft state* (replicas converge over time without constant coordination), *Eventually consistent* (may be stale now, converges later). It describes the AP pole, not a guarantee weaker-than-ACID marketing.

Accuracy corrections to “NoSQL has no transactions”:

- **MongoDB:** multi-document ACID transactions since 4.0 (replica sets) / 4.2 (sharded) — with real costs: use them for exceptional cross-document invariants, not as default style; single-document atomicity is usually the intended tool.
- **Redis:** single-command atomicity; `MULTI/EXEC` is *not* rollback-atomic like SQL (commands execute; no rollback on runtime error) — use Lua/`WATCH` or redesign for invariants. Say this precisely.
- **Cassandra:** lightweight transactions (Paxos LWT) exist but are expensive — batch ≠ transaction.
- **PostgreSQL** remains the reference for rich constraints, FKs, serialisable isolation (PG uses SSI; MySQL InnoDB `REPEATABLE READ` default + gap locks behave differently — know your dialect’s default isolation before quoting one).

---

## 7. RDBMS vs NoSQL — Decision Table (Corrected)

| Dimension | RDBMS (PostgreSQL/MySQL) | NoSQL (per family) | Interview nuance |
|---|---|---|---|
| Schema | Enforced upfront, migrations | Flexible/document or query-shaped tables | Flexible still needs app-side validation discipline (§2.2) |
| Relationships/joins | First-class: joins, FKs, constraints | Keys/embedding/denormalisation; graph traversals instead | “No joins” is a design choice, not a law — it moves work to write-time |
| Transactions | Full ACID, multi-row invariants | Varies: Mongo multi-doc TXN, Redis atomic ops, Cassandra limited | Ask “what invariant spans multiple records?” before ruling NoSQL in/out |
| Consistency | Strong by default (single primary) | Tunable: strong → eventual | Tunability is the feature *and* the footgun |
| Scaling | Vertical first; replicas/partitioning/sharding after | Horizontal-first design (sharding native in Cassandra/Dynamo-style) | Both can do both, at different engineering cost (§4) |
| Query flexibility | Ad-hoc SQL, analytics over same data | Predefined access patterns (wide-column), key lookup (Redis) | If analysts need arbitrary questions → relational/OLAP (§9) |
| Ops maturity/cost | Deep tooling, backups, hiring pool | Each store brings its own ops story; running 4 DBs well is expensive | Polyglot persistence is justified per workload, not by fashion |

**Decision heuristic:** start with PostgreSQL unless a specific force pushes you out — sustained write volume beyond one primary, ephemeral/TTL state, nested variable documents read whole, event-stream appends, or deep traversals. “Start relational, split out when measured” beats résumé-driven polyglot sprawl, and saying so shows engineering maturity.

**Five questions that decide almost every “which DB?” interview:**

```text
1. What invariant spans multiple records?        (balance = sum(entries) never negative?)
   ── yes, money/legal ──▶ ACID RDBMS first; NoSQL only if it enforces that invariant natively.
2. What is the dominant read?                     (point lookup? whole aggregate? partition scan? traversal?)
   ──▶ key-value / document / wide-column / graph respectively (§2). Design storage around THIS.
3. Sustained write rate vs one primary?           (measured? or guessed?)
   ── beyond one node with headroom ──▶ sharding-native store or sharded RDBMS (§4); guess ──▶ start PG, measure.
4. What staleness can users/business tolerate, for how long?  (§5–§6)
   ── seconds for a feed ✓ AP; zero for balance ✗. Put a number (or "none") in your answer.
5. Ad-hoc/reporting queries needed later?         ── yes ──▶ relational core + OLAP export (§9);
                                                  wide-column stores punish unmodelled questions (§2.3).
```

Worked mini-decision, row by row — “store application telemetry, ~50k writes/sec peak, dashboards ask for per-tenant and per-service counts by status”:

```text
Q1 invariant?      "event exists once per event_id" ──▶ UNIQUE constraint needed ──▶ PG enforces it;
                   Cassandra needs app-side deduplication or idempotency keys (repeated writes require deliberate modelling).
Q2 dominant read?  per-tenant time-window scan ──▶ wide-column (tenant,day)+event_ts partition fits (§2.3);
                   global status counts ──▶ pre-aggregate into a rollup table/stream, whichever store.
Q3 volume?         50k/s sustained ──▶ beyond a comfortable single PG primary write path ──▶ wide-column justified;
                   500/s ──▶ PG append table + partitioning by day is simpler and probably correct.
Q4 staleness?      dashboard seconds-stale ✓; billing export must reconcile exactly ──▶ separate exact path.
Q5 reporting?      analysts ad-hoc ──▶ CDC/ETL receipts into OLAP; never make the write store answer every question.
Verdict sentence: "Wide-column event log with PG (or OLAP) for exact reconciliation/reporting — split because
Q3/Q4 differ per consumer, not because NoSQL is generically better."
```

That last habit — ending with a split verdict and the measured reason — is the difference between a database-recall answer and an engineering-judgement answer.

---

## 8. “Which Database for X?” — Common System Scenarios

*(Illustrative general-purpose examples for interview practice.)*

| Scenario | Pick | Why (one breath) | Watch-out |
|---|---|---|---|
| Billing ledger, wallet balance, payment reconciliation | **PostgreSQL OLTP** | Money invariants span rows; FK/UNIQUE/CHECK + ACID TXN; auditability | Never eventual-consistent balances; sequence/ID generation under concurrency |
| OTP codes, login sessions, rate-limit counters | **Redis** | TTL expiry, atomic `INCR`/`SET NX`, sub-ms reads (§2.1) | Persistence/eviction config; don’t lose OTPs to cache eviction — separate instances/policies |
| Product/content catalog with evolving attributes | **MongoDB document** (or PG JSONB) | Whole-template fetch, evolving fields; PG JSONB is a perfectly good counter-answer | Cross-template reporting wants relational/OLAP export |
| High-volume IoT/clickstream/audit event log | **Cassandra-style wide-column** (or partitioned PG append table at smaller scale) | Write-optimised LSM, partition by `(tenant, day)`, time-ordered scans | Query-first modelling (§2.3); TTL/compaction strategy for retention |
| Social activity feed | **AP wide-column/Dynamo-style** | Fan-out-on-write, per-user timeline partitions, stale-for-seconds is fine | Hot partitions (celebrity/tenant skew); read-your-writes for the author |
| Fraud-ring / social graph | **Graph DB** (or PG recursive CTE if small) | Index-free adjacency, multi-hop traversals (§2.4) | Graph for traversal, not for bulk billing aggregates |
| User profiles + orders + payments (core product CRUD + reporting) | **PostgreSQL** | Relational core with joins/analytics; JSONB for genuinely variable attributes | Resist splitting proof-of-concepts per microservice without a measured need |

Pattern to verbalise: **system of record (durable, correct) vs cache/ephemeral vs append-only stream vs traversal index** — name the job, then the database follows.

---

## 9. OLTP vs OLAP (Source Q14, Expanded Brief)

| Aspect | OLTP | OLAP |
|---|---|---|
| Purpose | Run the business: short operational transactions | Answer questions: analyse history |
| Workload | Many tiny `INSERT/UPDATE/SELECT … WHERE pk=?` | Few huge scans/aggregations over billions of rows |
| Schema | Normalised (3NF-ish), update-friendly | Denormalised star/snowflake, read-friendly |
| Data | Current, mutable, small window | Historical, append-mostly, large window |
| Optimised for | Latency per transaction, concurrency | Throughput per query (columnar storage, partitions) |
| Examples | Checkout, wallet debit, OTP verify write | “Revenue by tenant by month”, churn dashboards |
| Failure if mixed | Dashboards’ full scans lock/slow OLTP writes | OLTP point-lookups crawl without row indexes |

Bridge line for interviews: export OLTP (CDC/replication/ETL) into an OLAP warehouse (columnar: BigQuery/Snowflake/ClickHouse-style) rather than running heavy analytics on the transactional primary; note modern “HTAP” systems blur this, but the workload physics (row vs column layout) still explains the split. For example, PostgreSQL serves e-commerce checkout and SaaS operations; nightly revenue and product-usage reporting belongs in OLAP.

---

## 10. Mistakes Students Make & How Interviewers Probe Deeper

**Typical mistakes**

1. Reciting “pick 2 of 3” without “P is mandatory; tradeoff is during partition” (§6).
2. “NoSQL = fast, SQL = slow” — Redis/Mongo are fast at their access patterns and painful outside them; a indexed PG point-lookup is also O(log n).
3. Choosing Cassandra for billing “because it scales” — unmergeable divergent balances, no FK invariants.
4. Using Redis `GET`+recompute+`SET` for counters (race) instead of atomic ops; treating cache as durable ledger.
5. “Schema-less = no schema ever” → production documents with 14 inconsistent shapes; every reader breaks differently.
6. Sharding by autoincrement/timestamp → one hot shard receives 90% writes; or querying wide-column store with ad-hoc filters it was never modelled for.

**Follow-up chain (expect this staircase):**

```text
Q: "What is CAP?"                                    (poster answer = pass/fail gate)
 └─► "Which DBs are CP vs AP?"                       (name + tunable nuance)
      └─► "Network splits for 30s. Walk me through reads/writes."   (partition walk-through §6)
           └─► "When the link heals, two writes exist. Now what?"    (conflict resolution: LWW/CRDT/app merge)
                └─► "So for wallet balance you'd pick…?"            (re-anchor to invariant: PG ACID, §8)
                     └─► "And OTP store? Consistency needs?"        (hint: short-lived, TTL'd value;
                                                                      strong-per-key via single-shard/atomic ops beats global scans)
```

> **⚠️ Trap #3 — “NoSQL replaces SQL”:** the industry outcome is polyglot: relational core + specialised stores per workload, with PostgreSQL JSONB/graph features absorbing many former NoSQL use-cases. Interviewers want “which tool for which invariant/access pattern”, never team scouting.

---

## Interview Q&A

**Q1. What is NoSQL, really — and does it replace SQL?**
NoSQL is a family of non-relational stores optimised per access pattern: key-value, document, wide-column, graph. It complements rather than replaces SQL — most systems keep a relational system of record (e.g. PostgreSQL for billing) and add Redis for sessions or a wide-column store for event logs. Pick by invariant and access pattern, not fashion.
*Go deeper:* MongoDB multi-document transactions (4.0+) and PG JSONB show the categories blur; “NoSQL = no ACID” is outdated.

**Q2. Explain CAP correctly in 30 seconds.**
In a distributed system partitions are unavoidable, so partition tolerance is given once you have more than one node. When a partition occurs you must choose: refuse/stall to stay consistent (CP) or keep answering possibly-stale (AP); with no partition you can have both consistency and availability. PACELC extends this: even without partitions you often trade latency for consistency.
*Go deeper:* CAP-C is linearisability, not ACID’s constraint-validity; AP systems need an explicit conflict-resolution rule.

**Q3. CP or AP for a wallet/billing service? For a social/notification feed?**
Billing is CP with ACID transactions — stale or divergent balances are money bugs, so prefer unavailability over incorrectness during a partition and enforce invariants with constraints. A notification/activity feed is AP: brief staleness is invisible to users, availability and write throughput matter, and conflicts are cosmetically mergeable.
*Go deeper:* Cassandra lets you tune per query (`ONE` vs `QUORUM`); the label is a dial position, not a religion.

**Q4. How would you store OTPs and sessions, and why not PostgreSQL?**
Redis: `SET otp:<phone> <code> EX 300`, atomic `INCR` on an attempts key, delete on successful verify; sessions as hashed values with sliding TTL. TTL expiry and atomic primitives solve the exact problems, at memory latency. PostgreSQL works too — Redis wins on expiry semantics, atomic counters, and keeping ephemeral churn off the transactional database.
*Go deeper:* discuss persistence/eviction so OTPs aren’t silently evicted; never `GET`-then-`SET` counters (race).

**Q5. MongoDB vs PostgreSQL for message templates — decide.**
Templates are read whole, fields vary by channel/locale, and integrity needs are modest — MongoDB documents (or PG JSONB) both fit; I’d pick PG JSONB if templates also join against tenants/billing in the same queries, MongoDB if document churn/volume dominates. The deciding questions are cross-entity invariants and reporting needs, not “JSON is modern”.
*Go deeper:* embedding vs referencing trade-offs (§3); add `$jsonSchema` validation in Mongo instead of free-for-all.

**Q6. What is eventual consistency? Give a stale-read timeline.**
Writes replicate asynchronously, so a read from a lagging replica can return the old value until replication catches up — then all replicas converge (assuming writes pause). Draw PRIMARY `v2` ACKed at t1, REPLICA still `v1` at t1 → stale read, `v2` by t3 (§5). Mitigate with read-your-writes sessions, primary reads, or quorum `W+R>N` when freshness matters.
*Go deeper:* bounded staleness; “eventual” promises convergence, never a deadline.

**Q7. How do NoSQL systems scale horizontally? What breaks?**
Replication copies data for availability/read scale; sharding splits rows by a partition key (e.g. `hash(tenant_id)`) so write capacity grows with nodes. What breaks: cross-shard joins/transactions, global ordering, and hot partitions if the key is monotonic or skewed. Shard-key choice is a query-design decision made upfront (query-first modelling in Cassandra).
*Go deeper:* vertical scaling still exists for every store; horizontal-first is a tendency of NoSQL designs, not a physical law.

**Q8. OLTP vs OLAP — why not just run reports on the main DB?**
OLTP is normalised, point-transaction workload optimised for per-txn latency; OLAP is denormalised/columnar, scan-and-aggregate over history optimised for throughput. Running month-revenue scans on the OLTP primary contends locks/IO with live checkouts, so export (CDC/ETL) to a warehouse instead.
*Go deeper:* HTAP blurs the line product-wise; the row-vs-column storage physics remains.

---

## Self-Check (cover and recall)

- [ ] I can name the four NoSQL families, their storage unit, and one correct fit + one anti-fit each (§2).
- [ ] I can walk the Redis OTP flow with TTL, `SET NX`, atomic `INCR`, single-use delete — and name the `GET`+`SET` race trap (§2.1).
- [ ] I can explain why “schema-less” is wrong and what MongoDB validation replaces DB-enforced schema with (§2.2).
- [ ] I can sketch a Cassandra `(tenant, day)` partition + clustering design and explain query-first modelling (§2.3).
- [ ] I can draw embedding-vs-referencing trade-offs and shard-key hotspot failures (§3–§4).
- [ ] I can draw the stale-read timeline and three fixes: read-your-writes, primary reads, `W+R>N` quorum (§5).
- [ ] I can state CAP correctly — P mandatory, C-vs-A *during* partition — plus the PACELC sentence (§6).
- [ ] I can distinguish CAP-C (linearisable) from ACID-C (valid states), and AP conflict resolution (LWW/CRDT/app merge) (§6).
- [ ] I can correct “NoSQL = no transactions” with MongoDB multi-doc TXN and Redis `MULTI` caveats (§6).
- [ ] I can map billing→PostgreSQL, OTP/session→Redis, event log→wide-column, feed→AP store, fraud rings→graph, with watch-outs (§8).
- [ ] I can contrast OLTP vs OLAP in one breath each and justify exporting to a warehouse (§9).
