# Databases — DBMS Notes (Complete)

General DBMS study notes for understanding and interviews, built from
[`Resources/DBMS_Full_Notes.pdf`](./Resources/DBMS_Full_Notes.pdf) (LEC-1–21) and
expanded with worked examples, traps, and interview Q&A. Topics the Full Notes
don't teach (concurrency-control theory, relational algebra, file organization,
window functions) are covered from a secondary crash-course source and labelled
as such in each file.

> **How to read a file:** start with the **Interview TL;DR**, work through the
> stepped examples, then finish with **Interview Q&A** + **Self-check
> (cover & recall)** — cover the answers and try to say them out loud.
>
> **Relationship to [`../SQL/`](../SQL/README.md):** that folder covers SQL *as a
> language* (DDL/DML/DQL, joins, constraints). This folder covers DBMS *theory*:
> design, normalization, transactions, concurrency, indexing, recovery, scaling.
> File 08 here (window functions/CTEs/patterns) deliberately goes deeper than
> basic SQL coverage there.

---

## Study Roadmap

| # | Module | Topics Covered | Source |
|---|---|---|---|
| 00 | [Introduction, DBMS Architecture & Data Models](./00-introduction-dbms-architecture-and-data-models.md) | Data vs information, database vs DBMS, file systems vs DBMS (7 problems), three-schema architecture, instance vs schema, data independence, DBA, 1-/2-/3-tier | LEC-1, 2 |
| 01 | [Normalization & Functional Dependencies](./01-normalization-and-functional-dependencies.md) | Anomalies, FDs, attribute closure, candidate keys, 1NF→2NF→3NF→BCNF→4NF, lossless join, dependency preservation, denormalization | LEC-11 (+ LEC-7) |
| 02 | [Transactions, ACID & Isolation Levels](./02-transactions-acid-and-isolation-levels.md) | All-or-nothing, crash timelines, ACID mechanisms, transaction states, dirty/non-repeatable/phantom/lost-update interleavings, per-problem isolation matrix, engine defaults, serializability/SSI | LEC-12 (+ Part 10) |
| 03 | [Concurrency Control, Locking & Deadlocks](./03-concurrency-control-locking-and-deadlocks.md) | S/X locks, 2PL strict vs basic, wait-for graphs, deadlock handling (Wait-Die/Wound-Wait), timestamp ordering, optimistic concurrency, MVCC intuition, retry patterns in code | Part 11 * |
| 04 | [Indexing, B+ Trees & File Organization](./04-indexing-btree-and-file-organization.md) | Search keys & pointers, dense vs sparse, primary/clustering vs secondary, multi-level/B+ tree search & height math, composite leftmost-prefix, covering indexes, when indexes hurt, `EXPLAIN`, heap/hash/clustered files | LEC-14 (+ Part 13) |
| 05 | [Relational Algebra, ER Model & Keys](./05-relational-algebra-er-model-and-database-design-basics.md) | ER: entities, attributes, cardinality/participation, extended ER (specialization/generalization/aggregation); ER→relational transform rules; relational model & key taxonomy; σ/π/∪/∩/−/×/join/division with SQL equivalents | LEC-3, 4, 7, 8 (+ Part 14) |
| 06 | [NoSQL, CAP Theorem & Choosing a Database](./06-nosql-cap-theorem-and-choosing-a-database.md) | Why NoSQL emerged, key-value/document/column/graph models, misconceptions (incl. ACID), SQL vs NoSQL, CAP (CA/CP/AP) + corrections, PACELC, eventual consistency, OLTP vs OLAP, “which DB for X” | LEC-15, 20 (+ Part 15) |
| 07 | [Recovery, WAL & Logging](./07-database-recovery-wal-and-logging.md) | Failure types, shadow-copy scheme, log-based recovery, WAL rule, undo/redo/undo-redo, steal/force buffer policies, checkpointing, ARIES sketch, backups + PITR | LEC-13 (+ Part 16) |
| 08 | [Advanced SQL: Window Functions, CTEs & Interview Patterns](./08-advanced-sql-window-functions-ctes-and-interview-patterns.md) | ROW_NUMBER/RANK/DENSE_RANK tie behaviour, LAG/LEAD, running totals & frames, recursive CTEs, EXISTS vs IN (NULL trap), 2nd-highest salary, top-N-per-group, self-join patterns | Part 17 * |
| 09 | [Database Design Case Study: E-Commerce](./09-database-design-case-study-e-commerce.md) | Requirement→entities→M:N resolution→keys/FKs→constraints→normalization check, full `CREATE TABLE`s, price snapshots, `ON DELETE` decisions, checkout transaction, design-interview walkthrough | LEC-3, 4, 8 (+ Part 18) |
| 10 | [Types of Databases, Clustering & Replication](./10-types-of-databases-clustering-and-replication.md) | Relational/object-oriented/hierarchical/network models, clustering & replica sets, master–slave (primary–replica) replication, synchronous vs asynchronous, replication lag | LEC-16, 17, 21 |
| 11 | [Partitioning, Sharding & Database Scaling Patterns](./11-partitioning-sharding-and-database-scaling-patterns.md) | Vertical vs horizontal partitioning, sharding + routing, scatter–gather, distributed databases; 7 scaling patterns as a stepped case study (query optimisation/pooling → scale-up → CQRS/read replicas → multi-primary → partition by function → scale-out → data-centre partition) | LEC-18, 19 |

\* LEC-5/6 in the Full Notes are image-only/absent and concurrency control, file
organization, and window functions aren't taught there — those sections come from
the secondary crash-course PDF and say so in their headers.

---

## Suggested Study Order

For a first complete pass, read in file order (00 → 11): each file assumes only
earlier ones. For targeted interview preparation, start from the question area:

- **“Explain normalization / find candidate keys”** → 01, with keys refresher in 05
- **“ACID, isolation levels, deadlocks”** → 02, then 03; recovery follow-ups → 07
- **“How does indexing work? Will this query use an index?”** → 04
- **“Design a schema for …”** → 05 (ER + transform rules), then 09 (full case study)
- **“SQL vs NoSQL / CAP theorem”** → 06; scaling follow-ups → 10, 11
- **“Write a query for …”** (2nd-highest, top-N per group, running total) → 08,
  plus basic SQL in [`../SQL/`](../SQL/README.md)

---

## Resources

- Primary source: [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) — LEC-1–21 (some lecture slides are image-only; notes fill those gaps from the secondary source)
- Secondary source: [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf) — Parts 9–19 used only where the Full Notes don't cover a topic
- SQL language notes: [SQL_Lecture_Notes.pdf](../SQL/Resources/SQL_Lecture_Notes.pdf) (basis of [`../SQL/`](../SQL/README.md))
