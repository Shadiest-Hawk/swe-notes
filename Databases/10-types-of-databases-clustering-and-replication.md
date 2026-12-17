# 10. Database Types, Clustering & Replication

> Based on LEC-16, LEC-17 and LEC-21 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf)

> **Interview TL;DR:** Database *types* are answers to "how is data structured, and how are relationships expressed?" — relational tables with keys and joins, hierarchical 1:N trees (one parent per child, fast top-down traversal, painful duplication), network graphs (a child may have many parents, more expressive but pointer-heavy and hard to maintain), object-oriented objects with identity/inheritance/encapsulation, and the NoSQL families covered in file 06. *Clustering* and *replication* are different ideas that are often confused: a **cluster** is a set of servers presented as one database service (load balancing + high availability), while **replication** is the mechanism that copies data from one node to others. The classic pattern is **master-slave (primary-replica)**: the master holds the true/latest data, all writes go to it, and reads are spread over slaves — synchronously (safer, slower) or asynchronously (faster, but replicas lag and can serve stale reads).

---

## 1. How to Think About "Types of Databases"

A database model answers three questions:

```text
1. STRUCTURE     What is the unit of data?       (row, record, object, document ...)
2. RELATIONSHIP  How is one thing linked to     (foreign key, parent-child pointer,
                 another?                        object reference ...)
3. QUERY STYLE   How do you find things?        (declarative SQL, top-down traversal,
                                                 navigation by pointers, method calls ...)
```

Every model below is a different trade-off among those three. There is no "best database" — there is a best *fit* for a structure, a relationship shape, and an access pattern. When an interviewer asks "types of databases", they want the taxonomy first, then the trade-off per type, then a concrete example.

> **Scope note:** NoSQL families (key-value, document, wide-column, graph), CAP theorem, and choosing-a-database criteria are covered in depth in [06-nosql-cap-theorem-and-choosing-a-database.md](./06-nosql-cap-theorem-and-choosing-a-database.md). This note gives NoSQL exactly one line in the taxonomy (§2) and otherwise stays with LEC-16's other models, plus clustering (LEC-17) and master-slave replication (LEC-21).

---

## 2. The Taxonomy at a Glance

| Model | Unit of storage | How relationships are expressed | Cardinality | Query style | Scaling story | Classic example |
|---|---|---|---|---|---|---|
| **Hierarchical** | Record in a tree (fields inside a record, one value each) | Parent → child pointer, top-down | Strictly 1:N; each child has **exactly one** parent | Traverse from the root down | Fast while the tree fits the questions; duplication grows fast outside it | IBM IMS; OS file systems / folder trees |
| **Network** | Record in a graph | Owner–member sets: a record can be member of many sets | 1:N sets composed freely → effectively M:N | Navigate pointers from a known starting record | Expressive, but navigation complexity grows with graph size | IDS, IDMS, TurboIMAGE |
| **Relational** | Row in a table; values joined by keys | Foreign key → primary key; lines are *logical*, not physical pointers | 1:1, 1:N, M:N (via junction table) all natural | Declarative SQL (`SELECT ... JOIN ... WHERE ...`) | Vertical scaling is easy; horizontal is possible but joins/distributed transactions get hard (§3) | MySQL, PostgreSQL, Oracle, SQL Server |
| **Object-oriented** | Object: state + methods, with a persistent **identity** | Object references (like pointers, but part of the object graph) | Any graph shape, incl. cycles | Navigate references / call methods; query languages (OQL) exist but are rarely the main path | Natural for object graphs; tooling/community is thin (§6) | ObjectDB, GemStone; ORM-backed apps |
| **Object-relational** (bridge) | Rows + user-defined/complex types | FKs, plus nested/collection columns | As relational | SQL, extended | Practically: relational DB + rich types (arrays, JSONB, inheritance tables) | PostgreSQL is the usual example |
| **NoSQL** | Non-tabular: document / key / wide-column / graph node | Embedding, denormalisation, or edges — varies by family | Varies | Varies by family | Built for horizontal scale-out and flexible schema | MongoDB, Redis, Cassandra, Neo4j — **see file 06** |

**Reading the table row by row:**

- Hierarchical and network are the *oldest* models (1960s–70s, CODASYL era). Relational (1970s, Codd) replaced them for general-purpose work because joins by *value* (keys) beat navigation by *pointer* unless your questions always follow the tree.
- Relational won by being **declarative**: you state *what* you want, the optimiser chooses *how*. Hierarchical/network systems make you write the *how* (start here, follow these pointers).
- Object-oriented came from the opposite direction: application objects first, persistence second — no impedance mismatch, but you inherit all the hard distributed-systems problems once the object graph no longer fits one machine.

> **5-line refresher (assumed known):** A *primary key* uniquely identifies a row; a *foreign key* points at another table's PK and the DBMS enforces it. `1:N` = many FKs reference one PK. `M:N` cannot live in one table — it needs a junction table with two FKs. Normalisation removes redundancy/anomalies from relational tables. SQL queries with `JOIN` reassemble related rows at read time.

---

## 3. Relational Databases (LEC-16 §1)

**Definition:** data lives in discrete tables based on the relational model; tables are linked by foreign-key fields and combined at query time with `JOIN`s, using SQL for CRUD.

```text
Student                Enrolment (junction)        Course
┌─────────┬────────┐   ┌──────────┬──────────┐    ┌──────────┬──────────────┐
│ roll_no │ name   │   │ roll_no▸ │ course_id▸│    │ course_id│ title        │
├─────────┼────────┤   ├──────────┼──────────┤    ├──────────┼──────────────┤
│ S1      │ Asha   │   │ S1       │ CS101    │    │ CS101    │ Intro to DB  │
│ S2      │ Ravi   │   │ S1       │ MA201    │    │ MA201    │ Linear Alg.  │
└─────────┴────────┘   │ S2       │ CS101    │    │          │              │
                       └──────────┴──────────┘    └──────────┴──────────────┘
        ▸ = foreign key            M:N resolved by the junction table
```

Worked read — "titles of courses Asha (S1) is enrolled in", stepped row by row:

```text
1. Student WHERE roll_no='S1'            -> 1 row (Asha)
2. Enrolment WHERE roll_no='S1'          -> 2 rows (CS101, MA201)
3. Course for each course_id             -> "Intro to DB", "Linear Algebra"
4. In SQL this is one declarative query:
   SELECT c.title FROM Student s
   JOIN Enrolment e ON e.roll_no  = s.roll_no
   JOIN Course    c ON c.course_id = e.course_id
   WHERE s.roll_no = 'S1';
```

**Strengths (per LEC-16, stated precisely):**

1. **Optimised for structured data** with a fixed, enforced schema; constraints (`PK/FK/UNIQUE/CHECK/NOT NULL`) keep invalid states out.
2. **Normalisation guarantees** — redundancy is controlled by design, so update/insert/delete anomalies are structurally prevented, not merely discouraged.
3. **SQL** — one well-known, declarative language for querying and manipulation; the optimiser, not the programmer, picks access paths.
4. **Ubiquitous since the 1970s** — huge user base, tooling, and hiring pool.

**Limits, stated accurately (correcting the common oversimplification):**

- The notes say "scalability issues (horizontal scaling)". The precise version: a relational DB scales **vertically** (bigger machine) very well. It *can* scale horizontally — read replicas (§8–§9), partitioning, sharding — but then cross-node joins, distributed transactions, and global constraints stop being free. That is a *cost gradient*, not impossibility. Saying "relational databases cannot scale horizontally" is wrong in an interview; saying "horizontal scaling trades away exactly the guarantees (joins, FKs, atomic multi-row transactions) that made relational attractive" is right.
- As data grows, keeping normalisation *and* performance may require denormalisation, indexes, or caching — deliberate, local compromises, not abandoning the model.

> **Trap:** "Relational = slow, NoSQL = fast." Speed depends on the access pattern and indexing, not the family label. A well-indexed relational lookup is routinely faster than an unindexed document scan — and vice versa. Interviewers probe exactly this slogan.

---

## 4. Hierarchical Databases (LEC-16 §4)

**Definition:** the schema is a **tree**. A root record links to child records; each child has **exactly one parent**; a parent may have many children (1:N all the way down). Each record holds fields, each field one value. Reading means **traversing from the root**.

### 4.1 Worked mini-diagram — university structure

```text
                        University
                        /         \
                  College A       College B
                  /      \            \
            Dept X       Dept Y     Dept Z
            /     \      /    \        \
       CS101    CS210  MA101 MA201   BIO110
        |        |      |      |        |
      Sec-1    Sec-1  Sec-1  Sec-1    Sec-1
   (each node has exactly ONE parent — the node above it)
```

Read "all courses in College A" by traversal:

```text
1. Start at root: University
2. College A                       (child of root)
3. Dept X, Dept Y                  (children of College A)
4. CS101, CS210, MA101, MA201      (grandchildren)
=> 4 courses found by walking down. Fast — IF the tree matches the question.
```

### 4.2 Where it breaks — the duplication problem, worked

Now CS101 is **cross-listed** in Dept Z as well (a joint Biology/CS course). In a tree, a child has one parent, so CS101 must exist **twice**:

```text
Dept X ──> CS101 (title="Intro to DB", room="R-12")
Dept Z ──> CS101 (title="Intro to DB", room="R-12")   <- same fact, stored twice
```

Step the failure:

```text
1. Room changes: R-12 -> R-20. Admin updates the Dept X copy only.
2. Student under Dept Z still sees R-12. Student under Dept X sees R-20.
3. The two copies now disagree — update anomaly, caused by structure,
   not by programmer carelessness. There is no way to say "same course,
   two parents" in a tree.
```

This is the model's defining limit: **any M:N reality forces duplicated subtrees**, and duplicated data diverges. LEC-16 states the same points: cannot describe a child with multiple parents; top-to-bottom search is required (no jumping straight to a node unless you know the full path); repeated storage is redundant.

**Where it is genuinely good:** when the data *is* a tree and questions always descend it — file systems/folder hierarchies, website navigation menus, org charts (each employee, one manager), BOM (bill of materials) explosions. Traversal is simple and fast because answering "everything under X" is literally "walk X's subtree". IBM IMS is the classic DBMS example; note modern systems often keep tree *views* over relational/graph storage rather than a native hierarchical engine.

> **Trap:** "Hierarchical databases are just folders on disk." Folders are a good intuition for the *shape*, but a DBMS adds concurrent access, recovery, and a query/traversal language. The exam-safe sentence: *physical storage is also hierarchical in most systems, and hierarchical models can serve as physical models — but the logical tree constraint (one parent) is the real defining property.*

---

## 5. Network Databases (LEC-16 §5)

**Definition:** the hierarchical model's extension. Records are organised as a **graph**: instead of one parent pointer, a child record may belong to **multiple parent records** through named *sets* (owner–member relationships).

### 5.1 Worked mini-diagram — the same university, as a graph

```text
                    Instructor I1 (Dr. Rao)
                   /                    \
            TEACHES (set)              TEACHES
                 /                          \
        Course CS101  <── cross-listed ──>  Course BIO110
           ^   \                              ^
   ENROLLED    \  ENROLLED            ENROLLED/
   (set)        \  (set)                 (set)
           |     \                          |
        Student S1 ──────────────── Student S2
           └──────── ENROLLED ────────┘

Rules now allowed:
  • CS101 has TWO "owners" above it: Instructor I1 and (via enrolment)
    Students S1, S2 — a child with multiple parents.
  • S1 is enrolled in CS101 and BIO110 — one student, many courses,
    with NO duplicated Course record. Course facts live exactly once.
```

Step the same update that broke the tree:

```text
1. Room changes R-12 -> R-20. Update the single CS101 record once.
2. Every student/instructor linked to CS101 now sees R-20.
   => The M:N duplication anomaly is gone. That is the model's win.
```

### 5.2 The cost: navigation complexity

```text
Q: "Titles of courses taught by I1?"
Hierarchical: descend one subtree.                       (easy)
Relational:   SELECT ... JOIN ... WHERE instructor='I1'  (declarative)
Network:      start at I1 record -> follow TEACHES set pointer-by-pointer
              -> land on each Course -> read title field.
              The programmer writes the path. Wrong path = wrong answer,
              silently (you get *some* courses, just not all).
```

LEC-16's listed disadvantages, made precise:

1. **Maintenance is tedious** — semantics live in pointer-chasing applications. Change the set structure and every navigation program breaks; there is no optimiser to re-plan.
2. **Retrieval can be slow** — not because graphs are inherently slow (following one pointer is O(1)), but because an *unanticipated* question ("all courses with room capacity < 30, whoever teaches them") forces scanning/visiting huge parts of the graph — there is no declarative query to re-express the question.
3. **Tiny community/tooling** today — IDS/IDMS/TurboIMAGE are historical systems; almost no modern ecosystem.

The accurate one-liner for interviews: *the network model fixed hierarchy's expressiveness (multi-parent) but kept pointer navigation, so applications became complex and fragile — which is precisely the pain the relational model removed by replacing pointers with values (keys) and adding SQL.*

> **Trap:** "Network model = graph database." Graph DBs (Neo4j etc., file 06) share the *shape* (nodes + edges) but modern ones offer declarative traversal query languages and ACID tooling. The 1970s network model required hand-written navigation. Same picture, very different contract — say which era you mean.

---

## 6. Object-Oriented Databases (LEC-16 §2)

**Definition:** based on the OOP paradigm. Data is stored as **objects** — state (attributes) plus methods — rather than rows. The three concepts LEC-16 names are the whole story:

| Concept | Meaning | Relational counterpart |
|---|---|---|
| **Object identity** | Every object has a persistent unique ID (OID) independent of its attribute values. Two objects with identical fields are still *different* objects. | Primary key — but a PK is made of *values*; change the key, change the identity |
| **Inheritance** | A class can extend another, inheriting attributes/behaviour and adding its own | No direct counterpart (emulated with joined tables / single-table inheritance) |
| **Encapsulation** | State is guarded by methods; other code interacts through an interface | Constraints/triggers only partially emulate this |

Plus: a rich type system with *structured and collection types* (an object can contain a list of objects as a field value, directly).

### 6.1 Worked sketch — inheritance + identity

```text
class Person   { name, email }
class Student  extends Person { roll_no, enrolled_courses : List<Course> }
class Teacher  extends Person { employee_id, teaches : List<Course> }

s1 = Student(name="Asha", roll_no="S1")     OID = 1042   (identity)
t1 = Teacher(name="Dr. Rao", employee_id="T9")  OID = 2077

s1.enrolled_courses  -> [ Course#881 (CS101), Course#903 (MA201) ]
t1.teaches           -> [ Course#881 ]

Asha changes her email: OID stays 1042. Identity ≠ attribute values.
"All Students" = all objects of Student class *and subclasses* (inheritance
gives you the IS-A hierarchy for free — SQL has no IS-A operator).
```

### 6.2 Advantages and disadvantages (LEC-16), with the precise mechanism

**Advantages:**

1. **Complex relations in one package** — a Student object *contains* its course list (references), so one fetch brings the aggregate together instead of reassembling it from tables. This is the same win document DBs later re-discovered by embedding (§2, file 06).
2. **Rich/varied types** — nested objects, collections, custom types, beyond flat scalar columns.
3. **Natural modelling of real-world problems + direct fit with OOP languages** — no object-relational impedance mismatch; no ORM layer rewriting objects into rows and back.

**Disadvantages:**

1. **Complexity → performance risk** — fetching/ traversing large object graphs, loading lazy references, and storing behaviour-coupled data can make read/write/update slow and unpredictable; the notes flag exactly this.
2. **No views like relational** and a weak query story — ad-hoc declarative querying was never the strength (OQL existed; the ecosystem simply did not adopt it).
3. **No community** — never widely adopted; tooling, drivers, and expertise are thin compared with relational/NoSQL.

**The accurate interview framing:** pure OODBMSs lost the market, but their *ideas* won — ORMs (Hibernate, SQLAlchemy) let you program against objects while relational stores the rows, and object-relational features (PostgreSQL arrays/JSONB/composite types, table inheritance) absorbed the rich-type demand. If asked "where do OODBMS live today?", answer: "mostly as a layer (ORMs) and features, not as standalone production databases."

> **Trap:** "Object-oriented DB = stores objects, therefore faster." The impedance-mismatch argument is real for *development speed on object-graph-shaped data*. It says nothing about query throughput — pointer-chasing an object graph across pages/machines is often *slower* than an indexed relational join. Separate the two claims.

---

## 7. NoSQL — One Line (Cross-Link Only)

Per LEC-16 §3 and file 06: **NoSQL ("not only SQL") stores data in non-tabular forms — document, key-value, wide-column, graph — with flexible schemas and horizontal scaling as the design centre.** Why those families exist, how to model for each, CAP trade-offs, and how to choose: [06-nosql-cap-theorem-and-choosing-a-database.md](./06-nosql-cap-theorem-and-choosing-a-database.md). Nothing more is needed here; do not re-derive it in a "types of databases" answer beyond naming the families.

---

## 8. Clustering — Replica Sets as One Service (LEC-17)

### 8.1 Definition and the careful distinction

LEC-17 defines database clustering as **combining more than one server/instance behind a single database** — replicate the same dataset on different servers so one machine need not carry everything. Two ideas are packed into that sentence, and interviews punish conflating them:

| Term | What it actually is | Question it answers |
|---|---|---|
| **Replication** | A *mechanism*: copy data/changes from one node to others (§9) | "How does node B get node A's data?" |
| **Cluster** | A *deployment shape*: several servers presented to clients as one database service, typically behind a load balancer / virtual endpoint | "What do clients connect to, and what happens when a node dies?" |
| **Shard / partition** (file 06-adjacent, LEC-18) | *Different* data on different nodes | "Where does this subset of rows live?" — **not** clustering |

A cluster *usually uses* replication to keep its members holding the same dataset ("replica-set"), but replication also exists with no cluster/load-balancer in front (one primary + one backup copy for disaster recovery), and a cluster's whole point — clients see one service — is a routing/availability property, not a copying property.

### 8.2 How it works

```text
                     ┌──────────────────────────────┐
   clients ────────► │  Load balancer / virtual      │
                     │  endpoint (one address)       │
                     └──────┬────────┬────────┬──────┘
                            │        │        │
                         Node 1   Node 2   Node 3      <- replica-set:
                            └────────┴────────┘           same dataset, 3 copies
                              (kept in sync by replication)

1. Request arrives at the virtual endpoint — client talks to ONE database.
2. Balancer routes it to a healthy node (round-robin / least-loaded).
3. If a node collapses mid-flight/mid-life, the next request is handled
   by another node: few or no total failures (LEC-17's exact claim).
```

### 8.3 Advantages (LEC-17), sharpened

1. **Controlled redundancy → availability.** The same data exists on multiple servers, so a server failure does not lose access to the data. LEC-17 explicitly warns: *do not confuse this with the bad redundancy of un-normalised tables.* Bad redundancy is **uncontrolled duplication with no sync mechanism** — copies diverge and produce anomalies. Cluster redundancy is **controlled, synchronised duplication** — divergence is prevented by the replication protocol. Same word, opposite meaning; say which you mean.
2. **Load balancing / scalability.** Workload is allocated across cluster members; more users are supported and traffic spikes are absorbed instead of concentrating on one machine. *Caveat to state out loud:* load balancing scales **reads** (and availability) well; it does not automatically scale **writes** to a single-dataset replica-set — writes must still be applied consistently everywhere (§9). "Clustering = unlimited scale-out" is the slogan to avoid.
3. **High availability.** Availability = fraction of time the database is reachable/usable. Extra machines + rerouting push it up: a node shutting down does not take the service down.

> **Trap:** "A cluster has the data partitioned across nodes, so queries get faster with more nodes." That describes *sharding/partitioning* (different subsets per node) — a cluster/replica-set holds the **same** data on each node, so a single query is not parallelised across nodes; the win is capacity (more concurrent clients) and survival (failover), not single-query speedup.

---

## 9. Master-Slave Replication (LEC-21)

### 9.1 The pattern (a.k.a. primary-replica; a CQRS-lite)

LEC-21: when request volume far exceeds what one DB server can handle, use master-slave — the classic **Pattern 3** split of reads from writes.

```text
                        WRITE path
   client ──INSERT/UPDATE/DELETE──► ┌──────────────────┐
                                    │  MASTER          │
                                    │  true/latest data│
                                    └────────┬─────────┘
                          replication        │  (sync or async — §9.3)
                                   ┌─────────┴─────────┐
                                Slave 1            Slave 2
   client ──SELECT (reads only)──► (replica)        (replica)
```

**Rules of the pattern:**

1. **The master holds the true/latest data.** All writes are directed to the master — it is the single source of truth, in order.
2. **Reads are done from slaves** (once replicated). Spreading read load is the entire performance point: a read-heavy site (catalogue browsing, enrolment listing, timetable lookup) no longer queues its reads behind writes on one machine.
3. **Replication distributes** master → slaves, synchronously or asynchronously depending on the system's need (§9.3).
4. **What overload looks like without it:** one master serving reads *and* writes slows everyone; latency climbs for reads and writes alike; the system degrades as a whole. The stated goals: safeguard reliability/availability, reduce latency, optimise IO.

**Modern terminology note:** "master/slave" is now usually written **primary/replica** (same architecture). Multi-primary variants exist (any node accepts writes) but add conflict-resolution problems and are *not* what LEC-21 describes — do not present multi-primary as the default form of this pattern.

### 9.2 Worked example — university enrolment, step by step

Setup: `Course(CS101, seats_total=60, seats_filled=59)`. One seat left. Master M, Slaves S1, S2, **asynchronous** replication (§9.3).

```text
t0  S1 has seats_filled=59          (replicas in sync so far)
t1  Asha enrols:  INSERT Enrolment + UPDATE Course SET seats_filled=60
    -> goes to MASTER only. Master commits: seats_filled = 60  ✓ true data
t2  Ravi opens the course page: SELECT seats_filled FROM ... replica S1
    -> S1 has not yet received t1's change: shows 59  ✗ STALE READ
    -> Ravi sees a free seat that no longer exists.
t3  Replication copy arrives at S1 (milliseconds–seconds later): 59 -> 60
t4  Ravi refreshes: shows 60. Correct again. The window t1..t3 = LAG.
```

Consequences to name in an interview:

- **Read-your-own-writes breaks**: Asha, redirected to a slave after enrolling, can fail to see her own enrolment until lag passes. Fix: read from master for that request/session, or wait-and-retry until replica catches up.
- **Business-visible staleness**: counts, balances, statuses shown from replicas are always "as of lag-ago". For a seat counter this is embarrassing; for a bank balance it is unacceptable — which is why the sync/async choice is a *correctness* decision (§9.3), not just a performance knob.

### 9.3 Synchronous vs asynchronous replication — the trade-off

| | Synchronous | Asynchronous |
|---|---|---|
| **Rule** | Master commits a write only **after** ≥1 slave acknowledges it | Master commits immediately; slaves copy **later** |
| **Freshness** | No committed write is lost if master dies; replicas never lag behind committed data (at acked slaves) | Replicas lag by an unbounded (usually small) window |
| **Latency / throughput** | Every write pays a network round-trip + slave fsync; write latency ↑, saturated slave slows the master | Write path is master-local: fast; replication happens in background |
| **Failure behaviour** | Master death: an acked slave can be promoted with **zero committed-data loss** | Master death mid-lag: writes not yet copied are **lost** on promotion |
| **Availability coupling** | Master depends on slave reachability — a slow/dead slave can block or fail writes | Master keeps serving writes during slave/network trouble |
| **Use when** | Correctness of every commit matters (payments, ledger, enrolment of last seat) | Reads dominate, staleness is tolerable (catalogue, feeds, reports), write latency matters |

```text
SYNC timeline:   client ──write──► M ──copy──► S1 ack ──► M commits ──► client OK
ASYNC timeline:  client ──write──► M commits ──► client OK
                                  M ──copy (later)──► S1 catches up
```

**Replication lag, defined:** `replica_time − master_time` — how stale a replica is. Lag grows when writes arrive faster than a slave applies them (busy master, slow network, big transactions, an overloaded slave). Monitoring lag is *the* operational number for this pattern; "replicas exist" without a lag alert is not a reliability story.

### 9.4 Failover — what "high availability" actually involves

```text
1. Master M dies. Slaves S1, S2 keep serving reads (stale by their lag).
2. Writes have nowhere to go: new commits must wait for a promotion.
3. Detection + election: pick a slave (usually the least-lagged) as NEW master.
4. Old master's un-replicated writes (async case) are gone for good.
   Other slaves re-point replication to the new master and catch up.
5. Clients reconnect via the virtual endpoint (§8.2) — the "one database"
   illusion is what makes this survivable without app rewrites.
```

Failure mode worth naming: **split-brain** — if M is merely *partitioned* (alive but unreachable) while a new master is promoted, two nodes both accept writes as "the master" and their data diverges irreconcilably. Real systems prevent it with fencing/leases/quorum checks. You do not need the protocol in an interview; you need to know the hazard exists and that "promote another node" is not free.

### 9.5 What master-slave does NOT solve

| Problem | Master-slave helps? | Why / what actually helps |
|---|---|---|
| Read overload (reads ≫ writes) | ✅ Core use-case | Reads scale across slaves |
| Write overload | ❌ | All writes still funnel through ONE master; help comes from sharding/multi-primary/CQRS at app level (LEC-19 patterns) |
| Single-query speed | ❌ | Query still runs on one node; indexes/optimisation help |
| Data growth beyond one machine | ❌ | Every replica holds the *whole* dataset; sharding (different data per node) is the answer |
| Disaster recovery (site loss) | Partially | A remote replica *can* be promoted — with its lag as data-loss window (async) or latency cost (sync) |

> **Trap:** "Master-slave replication gives us horizontal scaling." It gives horizontal scaling **for reads**. The write path remains a single-master bottleneck — LEC-21's own framing is IO optimisation under read/write overload, with the master as the true/latest-data bottleneck. Interviewers accept "scales reads, not writes" and reject the unqualified slogan.

> **Trap:** "Synchronous replication is strictly better because it's consistent." Sync trades write latency and availability-coupling for freshness. Async is the *correct* choice for read-heavy, staleness-tolerant workloads. The marks are in matching the mode to the requirement (§9.3 table), not in ranking them absolutely.

---

## 10. Putting It Together — Choosing in One Pass

```text
"Which database type / topology for this system?"

1. SHAPE      Tree-shaped data, always top-down? → hierarchical thinking
              (or tree views). Graph-shaped with multi-parent links?
              → network/graph thinking. General structured data with
              ad-hoc joins? → relational. Object graphs in one OO app? →
              OO/ORM. (Non-tabular scale-out needs? → file 06 families.)
2. RELATIONSHIPS  M:N everywhere? Relational junction tables (or graph
              edges). One-parent chains only? Tree may genuinely win.
3. LOAD       Reads dominate + staleness OK → master + async slaves.
              Every commit must survive → synchronous replication.
              One server down must not stop the service → cluster behind
              a virtual endpoint (§8) with failover (§9.4).
4. WRITES     Write-bound? Master-slave will not save you (§9.5) —
              say so, and name sharding/multi-primary as the next rung.
```

Worked contrast — "cab-booking app, bookings read 100× more than written" (generic domain):

```text
Model:    relational (Trips, Drivers, Riders, Payments — joins everywhere,
          money needs constraints/transactions). Not a tree: a trip links
          one rider + one driver + one car (M:N over time). §3 applies.
Topology: primary handles booking writes; 2 replicas serve rider/driver
          location reads and trip history. Async replication: a trip
          status shown 200ms stale is harmless. Payment writes: if they
          must be read back immediately, read-your-write goes to primary
          (§9.2). This is LEC-19 Pattern 3 = LEC-21 master-slave.
```

---

## Interview Q&A

**Q1. What are the types of databases? Compare them in one breath each.**
Relational: tables + FKs + SQL, M:N via junctions, declarative — the general-purpose default. Hierarchical: 1:N tree, one parent per child, top-down traversal — fast for tree data, duplicates anything multi-parent. Network: graph of records with multi-parent sets — expressive, but hand-navigated pointers make apps fragile. Object-oriented: objects with identity/inheritance/encapsulation — natural for OO apps, thin ecosystem. NoSQL: non-tabular families optimised per access pattern (see file 06). The comparison axes are structure, how relationships are expressed, and query style — pointers vs keys vs references.

**Q2. Why did the relational model replace hierarchical and network models?**
Because joins by *value* (keys) replaced navigation by *pointer*. In hierarchical/network systems the programmer writes the access path, so unanticipated questions are expensive or impossible, and schema changes break application code. Relational lets you declare *what* you want in SQL and lets the optimiser choose the path — and M:N needs no duplication (the tree's fatal flaw) and no fragile set structures (the network's flaw).

**Q3. Give a case where a hierarchical model is genuinely the right shape.**
Data that *is* a tree and is only ever read top-down: file-system/folder structures, website navigation, org charts, bill-of-materials. Traversal answers "everything under X" in one subtree walk. The moment a node needs two parents (cross-listed course, shared component), the tree forces duplication and update anomalies — which is the signal to leave the model.

**Q4. What is object identity, and why does it matter?**
Every object carries a persistent OID independent of its attribute values: two students with the same name/email are still two objects, and changing an attribute never changes identity. Relational PKs are made of values, so identity and values are fused — change the roll number and you have, formally, a different row. OID is what lets an object graph be navigated by reference without key bookkeeping.

**Q5. Clustering vs replication vs sharding — distinguish them.**
Replication is the *copying mechanism* (node A → node B). A cluster is a *deployment shape*: multiple servers behind one virtual endpoint presenting one database service, giving load balancing and failover — replica-set clusters hold the *same* data on each node. Sharding/partitioning puts *different* subsets on different nodes. Clusters usually need replication internally; replication can exist without a cluster (a backup copy); neither is sharding.

**Q6. Explain master-slave replication. Where do reads and writes go?**
The master holds the true/latest data and takes **all writes**; slaves receive copies via replication and serve **reads**. It exists to fix IO overload: without it, one database absorbs reads+writes and everyone slows down. It scales reads horizontally — writes still funnel through the single master, which is the pattern's stated limit.

**Q7. Synchronous vs asynchronous replication — trade-off and when each?**
Sync: the master waits for a slave ack before committing — no committed write is lost on master failure, but write latency rises and the master is coupled to slave health. Async: commit first, copy later — writes are fast and decoupled, but replicas lag and un-copied writes can be lost if the master dies. Choose sync where every commit must survive (payments); async where reads dominate and brief staleness is acceptable. The number you monitor is replication lag.

**Q8. A user writes, then reads from a replica and doesn't see their write. Why, and what's the fix?**
Replication lag (§9.2): with async replication the write is committed on the master but not yet copied to that slave. Fixes: read-your-own-writes from the master for that session/request, or read from a replica only after confirming it has caught up to your write position. This stale-read window is the defining cost of async replication — name it before the interviewer does.

**Q9. "Clustering gives us redundancy — isn't redundancy bad in databases?"**
Two different redundancies. *Uncontrolled* duplication (unnormalised tables, duplicated tree subtrees) has no sync mechanism, so copies diverge into anomalies. *Cluster* redundancy is controlled, synchronised duplication whose entire purpose is availability: if one server fails, the data is still reachable on the others. The synchronisation is what separates the two meanings of the word.

---

## Self-check (cover and recall)

- [ ] Can I list the five model families (hierarchical, network, relational, object-oriented, NoSQL) with structure + relationship mechanism + query style for each?
- [ ] Can I draw the hierarchical tree and the cross-listed-course duplication failure, ending in the update anomaly?
- [ ] Can I draw the network graph for the same data and show the single-record update that fixes the anomaly — and name navigation complexity as the cost?
- [ ] Can I define object identity, inheritance, encapsulation with a Student/Teacher example, and state why pure OODBMSs lost but ORMs/object-relational features won?
- [ ] Can I correct "relational can't scale horizontally" into the precise cost-gradient statement?
- [ ] Can I distinguish cluster vs replication vs sharding in three sentences, including what a replica-set cluster holds (same data) vs shards (different data)?
- [ ] Can I explain controlled vs uncontrolled redundancy (why cluster redundancy is not an anomaly)?
- [ ] Can I draw master → slaves, state "writes to master, reads from slaves", and name this as the LEC-19 Pattern 3 / CQRS-lite read-write split?
- [ ] Can I step through the enrolment lag example (t1 write → t2 stale read → t4 caught up) and define replication lag?
- [ ] Can I give the sync vs async table (freshness, latency, failure loss, coupling) and one correct use-case for each?
- [ ] Can I list what master-slave does *not* fix (write bottleneck, single-query speed, whole-dataset-per-replica) and what does?
- [ ] Can I sketch failover (detect → promote least-lagged slave → re-point → endpoint survives) and name split-brain as the hazard?
