# 04. Indexing & File Org

> Based on LEC-14 (Indexing) of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) and Parts 12 (Indexing) and 13 (File Organization) of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf)

> **Interview TL;DR:** An index is a separate, sorted shortcut structure — almost always a B+ tree — that lets the database jump to the matching rows in a few page reads instead of scanning the whole table. `O(log n)` B+ tree search means even 10 million rows need only ~3–4 disk pages touched per lookup, and the linked leaves make range queries fast too. The trade-off is paid on every `INSERT`/`UPDATE`/`DELETE`, so you index the columns you *look up, join, sort by, or range-scan* — not every column.

---

## 1. Why a Full Table Scan Hurts: Pages and I/O, Not Rows

### Intuition first

Imagine finding one customer's orders in a printed register with 1 million entries and no index. You start at page 1 and flip, flip, flip. You might be lucky (row on page 1) or unlucky (last page) — on average you read **half the register**. A textbook index at the back fixes this: look up the name once, jump straight to the page. A database index is that back-of-book index, except it is a tree, not a flat list.

### The unit that matters is the page, not the row

Databases do not read "rows" from disk; they read **pages** (blocks), typically 8 KB (PostgreSQL) or 16 KB (MySQL/InnoDB). Reading one page brings every row packed into it.

Worked numbers — an `orders` table in a generic e-commerce store (1 million rows):

| Assumption | Value |
|---|---|
| Rows in table | 1,000,000 |
| Average row size (id, customer_id, amount, status, timestamps…) | ~200 bytes |
| Page size | 8 KB (PostgreSQL) |
| Rows per page | ~8,192 / 200 ≈ **40 rows** |
| Pages in the table | 1,000,000 / 40 ≈ **25,000 pages** (~200 MB) |

A query like this:

```sql
SELECT * FROM orders WHERE order_id = 742001;
```

| Plan | Pages read from disk (cold cache) | Why |
|---|---|---|
| Full (sequential) scan | up to **25,000 pages** — every page, checking each row | No shortcut exists; the row could be anywhere |
| Index lookup | **3–4 pages** (root → internal → leaf → data page) | Tree search, see §4 |

That is not a 2× or 10× difference — it is roughly **three to four orders of magnitude** of I/O. If the table is cached in RAM (buffer pool / shared buffers), a full scan is "only" CPU + memory bandwidth, which is why small tables scan fine. The pain appears at scale, on cold pages, and when the same lookup runs thousands of times per second (a background job repeatedly polling for pending orders, say) — repeated full scans multiply the damage.

> **Key sentence for the interview:** "A full scan costs O(table size) page reads; an index lookup costs O(height of tree) page reads, and the height is almost always 3–4."

### What "no index" really means

Without a secondary index, the only sorted structure you have is:

- **Heap order** (default in PostgreSQL, and the table layout behind MySQL non-clustered indexes): rows sit wherever they were inserted. Lookup by any value = scan everything.
- **Primary-key order** (InnoDB clustered, §8): lookup by PK is fast *by luck of layout*, but lookup by `customer_id` or `status` still scans.

So an index is not decoration on top of the table — it is an *additional access path* into the data.

---

## 2. What an Index Is (Precise Definition)

> **Definition:** An index is a separate data structure, maintained by the DBMS alongside the table, that stores **(indexed column value → pointer to the row)** pairs in sorted order, enabling the engine to find rows by value in `O(log n)` page reads instead of scanning the table.

LEC-14 names the two halves of each index entry — learn both words:

| Term (LEC-14) | Meaning |
|---|---|
| **Search key** | A copy of the primary key / candidate key (or, more generally, the indexed column values) stored in the index entry. The index is searched *by* this value. |
| **Data reference** (pointer) | The address of the disk block where the record with that search-key value lives. The index entry does not (usually) hold the whole row — it holds a way back to it. |

Two properties LEC-14 stresses:

- **The index file is always sorted** on its search key. That sortedness is the whole mechanism: binary search / tree descent works only because entries are in key order. (In a B+ tree this becomes "leaves in key order, internal separators in key order" — §3.)
- **An index is optional and secondary.** It speeds up `SELECT`/`WHERE` access, but it is not the primary means of accessing a tuple — the data file is. You can always drop an index and the table still works (just queries get slower); you cannot drop the table and keep the data in the index (except covering-index tricks, §8, which still fetch from the index *instead of* the table for specific queries).

Three consequences follow from that one sentence:

1. **It stores a copy of the indexed columns.** Indexing `orders(customer_id)` duplicates every customer_id into the index. Storage is never free.
2. **It must be kept current.** Every `INSERT` adds an entry, every `DELETE` removes one, every `UPDATE` of an indexed column deletes + reinserts. This is *write amplification* (§10).
3. **It is sorted.** Sortedness is what buys fast equality search, range search, `ORDER BY`, `MIN`/`MAX`, and `GROUP BY` without a sort step.

```sql
-- MySQL / PostgreSQL syntax is the same for this
CREATE INDEX idx_orders_customer ON orders (customer_id);

-- Composite index: indexed on (customer_id, status) together, in that order
CREATE INDEX idx_orders_cust_status ON orders (customer_id, status);

-- Unique index: also enforces uniqueness (like a UNIQUE constraint)
CREATE UNIQUE INDEX idx_customers_email ON customers (email);

-- Drop it (MySQL syntax shown; PostgreSQL is DROP INDEX idx_orders_customer;)
DROP INDEX idx_orders_customer ON orders;
```

> **Interview trap:** Creating an index does **not** guarantee it will be used. The query planner estimates costs (rows scanned vs rows matched) and may still choose a sequential scan — correctly — if your filter matches 40% of the table. §11 shows how to check with `EXPLAIN`.

---

## 3. B+ Tree Anatomy: Internal Nodes, Leaves, Fanout

Relational databases (InnoDB, PostgreSQL, Oracle, SQL Server) use **B+ trees** for ordered indexes. Forget the "binary tree" picture from DSA — a B+ tree is a *wide, shallow* tree designed around disk pages.

### One node = one page

Each node occupies one page (~8–16 KB) and holds many keys:

| Node type | What it stores | What it does **not** store |
|---|---|---|
| **Internal (non-leaf)** | Separator keys + pointers to child pages | No row data — purely a routing directory |
| **Leaf** | Index key values + pointers to actual rows (or, in a clustered index, the full rows) | — |
| **Root** | Same as internal, but it is the entry point; root is always in cache | — |

### ASCII picture

```text
                    ┌──────────────────────────────┐
                    │  ROOT (internal, 1 page)     │
                    │  keys: [ 400 | 800 ]         │
                    └───────┬──────────┬───────────┘
                            │          │
              ┌─────────────┘          └─────────────┐
              ▼                                      ▼
   ┌────────────────────┐                ┌────────────────────┐
   │ INTERNAL           │                │ INTERNAL           │
   │ keys: [200 | 300]  │                │ keys: [500 | 700]  │
   └──┬──────┬──────┬───┘                └──┬──────┬──────┬───┘
      │      │      │                       │      │      │
      ▼      ▼      ▼                       ▼      ▼      ▼
  ┌──────┐┌──────┐┌──────┐              ┌──────┐┌──────┐┌──────┐
  │ LEAF ││ LEAF ││ LEAF │── sibling ──▶│ LEAF ││ LEAF ││ LEAF │
  │100-199│200-299│300-399               │500-..│ ..   │ ..   │
  └──────┘└──────┘└──────┘               └──────┘└──────┘└──────┘
        └────────── leaves linked left → right ──────────┘
```

Two design choices are doing all the work:

- **Leaves are linked** (a doubly/single linked list across sibling leaves). That is what makes range queries cheap: find the first leaf, then walk sideways (§6).
- **Internal nodes hold only routing keys**, so one internal page can hold *hundreds* of separators. This is **fanout** — the number of children per node.

### Height arithmetic (say this in the interview)

Fanout depends on key size and page size. A rough, interview-safe figure: **fanout ≈ 100** (often 100–1000 for small integer keys on 16 KB pages).

```text
Height 1 (root is also a leaf):        100 keys
Height 2:  100 × 100 leaf entries  =         10,000 keys
Height 3:  100 × 100 × 100         =      1,000,000 keys   ← 1M rows in 3 page reads
Height 4:  100^4                   =    100,000,000 keys   ← 100M rows in 4 page reads
```

> **The punchline:** Because capacity grows *exponentially* with height while search cost grows *linearly* (one page read per level), a B+ tree over 1 billion rows is still only ~4–5 levels deep. Root and first internal level are permanently cached in memory, so a typical lookup touches **0–1 cold disk pages** in the internal levels plus the leaf and the data page.

Compare with a binary search tree (fanout 2): `log2(1,000,000) ≈ 20` page reads. Fanout is the whole trick.

> **Accuracy note vs. the source PDF:** The crash course says "B-tree… O(log n)". Correct, but the operative detail is the *base* of the logarithm: with fanout ~100 it is effectively `log₁₀₀(n)`, which is why real indexes stay 3–4 levels for billions of rows. Interviewers probe exactly this.

---

## 4. Worked Search: Walking a Mini B+ Tree Row by Row

Concrete table (small enough to see every row):

```sql
CREATE TABLE customers (
    customer_id INT PRIMARY KEY,
    name        VARCHAR(50),
    city        VARCHAR(50)
);

INSERT INTO customers VALUES
    (101, 'Asha',  'Delhi'),
    (102, 'Rahul', 'Pune'),
    (103, 'Meera', 'Jaipur'),
    (104, 'Vikram','Indore'),
    (105, 'Sara',  'Goa'),
    (106, 'Imran', 'Lucknow');
```

Imagine a B+ tree index on `customer_id` built over these keys (simplified, fanout 2, so you can see the walk):

```text
                         ┌───────────────┐
                         │  ROOT: [104]  │   separator: <104 goes left, >=104 goes right
                         └──────┬────────┘
                   ┌────────────┴────────────┐
                   ▼                         ▼
          ┌────────────────┐        ┌────────────────┐
          │ INTERNAL: [102]│        │ INTERNAL: [105]│
          └───────┬────────┘        └───────┬────────┘
        ┌─────────┴─────────┐       ┌───────┴─────────┐
        ▼                   ▼       ▼                 ▼
   ┌──────────┐       ┌──────────┐┌──────────┐  ┌──────────┐
   │ LEAF     │       │ LEAF     ││ LEAF     │  │ LEAF     │
   │ 101:Asha │  ↔    │ 102:Rahul││ 104:Vikram│↔ │ 105:Sara │
   │          │       │ 103:Meera││          │  │ 106:Imran│
   └──────────┘       └──────────┘└──────────┘  └──────────┘
```

**Query:** `SELECT * FROM customers WHERE customer_id = 105;`

Step through it:

| Step | Page read | Decision |
|---|---|---|
| 1 | Root `[104]` | 105 ≥ 104 → go **right** |
| 2 | Internal `[105]` | 105 ≥ 105 → go **right** |
| 3 | Leaf `[105:Sara, 106:Imran]` | Key 105 found → follow its pointer to the row |

Three page reads for what, in a real tree with fanout 100, might be *two* (root + leaf). No other rows were touched. `101`, `102`, `103`, `104` were never read.

**Query:** `SELECT * FROM customers WHERE customer_id = 102;` → Root: 102 < 104, go left. Internal `[102]`: 102 ≥ 102, go right. Leaf `[102:Rahul, 103:Meera]` → found. Notice the separator key `102` in the internal node is a *copy used for routing* (in B+ trees it is typically the smallest key of the right subtree) — the real data lives only in the leaf.

---

## 5. B-Tree vs B+ Tree

The source PDF says "databases use B-trees". In practice, **almost every row-store RDBMS index is a B+ tree variant** (InnoDB explicitly calls its structure a B+ tree). Know the difference:

| Feature | B-tree | B+ tree |
|---|---|---|
| Row pointers stored in | Internal nodes **and** leaves | **Leaves only** |
| Internal nodes | Hold real keys + data pointers (fewer routing slots per page) | Hold separator copies only → **higher fanout** |
| Equality search | May stop at an internal node | Always descends to a leaf |
| Range scan | Awkward in-order traversal across levels | **Walk the linked leaf list** — sequential, cache/page friendly |
| Full index scan | Possible but jumps between levels | Leaves are the table in order — clean sequential pass |
| Used by | Textbooks, some KV stores (LMDB uses a B+ tree actually), filesystem variants | **InnoDB, PostgreSQL, Oracle, SQL Server indexes** |

> **Interview one-liner:** "B+ tree = B-tree with all data pushed to linked leaves and bare separator keys in internal nodes — higher fanout, shallower tree, and range scans become a sideways walk along leaves."

---

## 6. Range Queries on Leaves

**Query:** all customers with `customer_id BETWEEN 102 AND 105`.

Using the mini tree from §4:

```text
1. Descend to the leaf containing 102:   root → left → leaf [102:Rahul, 103:Meera]
2. Collect 102, 103.
3. Follow the sibling pointer → leaf [104:Vikram, 105:Sara]
4. Collect 104, 105. Next key (106) is out of range → STOP.
```

Total pages touched: ~4 (2 internal + 2 leaves), and every row read was a row returned. This is why these all work well with a B+ index:

```sql
SELECT * FROM orders WHERE created_at >= '2026-12-01' AND created_at < '2026-12-02';
SELECT * FROM orders WHERE order_id > 900000 ORDER BY order_id LIMIT 100;
SELECT * FROM customers WHERE name LIKE 'Ra%';   -- prefix range: 'Ra' <= name < 'Rb'
```

And why this does **not** use a B-tree index (the value is not sorted by the column alone):

```sql
SELECT * FROM customers WHERE name LIKE '%ahul';  -- leading % → not a range, must scan
```

> **Misconception to kill:** "Hash indexes support `BETWEEN`" / "any index speeds up any filter". No — order-based (B+ tree) indexes support ranges, ordering, `MIN`/`MAX`, and prefix `LIKE`. Hash indexes support equality only (§9).

---

## 7. Point Lookups vs. Scans: What the Optimizer Chooses

Given a choice, the planner picks based on **selectivity** (fraction of rows matched):

| Filter matches | Likely plan | Reason |
|---|---|---|
| 1 row by PK/unique (`order_id = 742001`) | Index (point) lookup | 3 page reads beat 25,000 |
| A handful of rows (`customer_id = 42` with few orders) | Index lookup + heap/clustered fetch per row | Cheap tree descent + few random fetches |
| 40% of the table (`status = 'SENT'` where 40% are sent) | **Sequential scan** (often correct!) | 10,000 scattered random page fetches via index ≫ 25,000 sequential page reads; sequential I/O is also cheaper per page |
| No filter at all (`SELECT COUNT(*)`) | Index-only scan over the smallest index, or seq scan | Planner picks whichever touches fewer pages |

In everyday use: a background job checking `WHERE status = 'PENDING'` on a table where only 0.1% are pending → index wins. A nightly report over all of today's orders → scan wins, and forcing an index with hints (`USE INDEX` in MySQL) would *slow it down*.

---

## 8. Clustered vs Secondary Indexes (InnoDB vs PostgreSQL)

### The one concept, two layouts

**Clustered index:** the index *is* the table. Rows are physically stored in key order inside the leaf pages of the clustering tree. There is exactly one clustering order per table, hence **at most one clustered index**.

**Secondary (non-clustered) index:** a *separate* tree whose leaves store `(indexed value, pointer-to-row)`. Multiple secondary indexes can coexist; the table data itself lives elsewhere.

### InnoDB (MySQL): the PK is the clustered index

InnoDB tables are B+ trees keyed by the primary key; the full row sits in the leaf.

```text
InnoDB table = clustered index on PK
┌─────────────────────────────────────────────────────────┐
│ Leaf pages (IN PK ORDER): full row                      │
│  101 Asha Delhi | 102 Rahul Pune | 103 Meera Jaipur ... │
└─────────────────────────────────────────────────────────┘

Secondary index on city (separate tree):
┌─────────────────────────────────────────────────────────┐
│ Leaf: (city → PK)      Delhi→101, Pune→102, Jaipur→103  │
└─────────────────────────────────────────────────────────┘
```

**Double lookup:** `SELECT * FROM customers WHERE city = 'Pune'` on a secondary index costs **two tree descents**:

1. Secondary index: find `('Pune', 102)` — leaf entries point to the **PK value** (not a physical address).
2. Clustered index: use PK 102 to find and return the full row.

### PostgreSQL: heap-organized, PK is just an ordinary (unique) index

```text
PostgreSQL table = HEAP file (rows wherever inserted; no intrinsic order)
┌─────────────────────────────────────────────────────────┐
│ Heap pages: 102 Rahul Pune | 101 Asha Delhi | ...       │
│   each row has a physical TID (page, offset)            │
└─────────────────────────────────────────────────────────┘
        ▲                                   ▲
        │ TID                               │ TID
 PK index on customer_id          Secondary index on city
 (customer_id → TID)              (city → TID)
```

A secondary-index lookup in PostgreSQL is: descend the index → get the TID → fetch the heap page. One descent + one heap fetch — structurally the same cost as InnoDB's "double lookup", just the second hop is a direct physical pointer instead of a second tree search.

### Comparison table

| Aspect | InnoDB (MySQL) | PostgreSQL |
|---|---|---|
| Table storage | Clustered B+ tree on PK (or hidden rowid if no PK) | Heap file + separate indexes |
| `PRIMARY KEY` creates | The clustered index itself | A **unique secondary index** on the heap |
| Secondary leaf stores | Indexed value + **PK** | Indexed value + **TID** (physical row address) |
| Fetching full row via secondary index | Second tree descent by PK ("double lookup") | One heap fetch by TID |
| PK lookup | One descent, row is in the leaf | Index descent + heap fetch |
| `ORDER BY pk` | Already sorted (clustered) | Index can supply order |

### Covering index: skipping the second hop

If every column the query needs is *in the index*, the engine can answer from the index alone — **no heap/clustered fetch at all**. This is an **index-only scan** (PostgreSQL) / **covering index scan** (InnoDB).

```sql
CREATE INDEX idx_orders_cust_status_time ON orders (customer_id, status, created_at);

-- Covered: everything needed (customer_id, status, created_at) is in the index
SELECT customer_id, status, created_at
FROM orders
WHERE customer_id = 42 AND status = 'PENDING';

-- NOT covered: shipping_address is not in the index → must fetch the row for each match
SELECT shipping_address FROM orders
WHERE customer_id = 42 AND status = 'PENDING';
```

InnoDB bonus: because secondary leaves already carry the PK, a secondary index on `(customer_id)` implicitly "covers" queries selecting only `customer_id` and the PK. PostgreSQL requires the PK column to be explicitly included in the index definition to be covering.

> **Why interviewers love this:** "How would you make *this exact dashboard query* faster without changing the table?" → "Add a covering index on the filter + selected columns so it's index-only." That is a production-grade answer, not a textbook one.

---

## 9. Composite Indexes and the Leftmost-Prefix Rule

A composite index on `(a, b, c)` is sorted **first by `a`, then by `b` within each `a`, then by `c`**. Picture a phone book sorted by (surname, first name): superb for "Smith, John", useless for "John Smith" alone.

```sql
CREATE INDEX idx_orders ON orders (customer_id, status, created_at);
-- Internal order looks like:
-- (42, 'PENDING', 2026-12-01...), (42, 'PENDING', 2026-12-02...),
-- (42, 'SENT', ...), (43, 'PENDING', ...), (43, 'SENT', ...)
```

### Hit / miss table

| Query predicate | Uses the index? | Why |
|---|---|---|
| `customer_id = 42` | ✅ full prefix | Leftmost column pinned |
| `customer_id = 42 AND status = 'PENDING'` | ✅ full prefix | First two columns pinned |
| `customer_id = 42 AND status = 'PENDING' AND created_at >= '2026-12-01'` | ✅ **ideal** | ≈, ≈, then range — the classic pattern |
| `status = 'PENDING'` | ❌ (normally skips) | Leftmost column missing — values are scattered across every customer |
| `created_at >= '2026-12-01'` | ❌ | Same — third column alone is not a prefix |
| `customer_id = 42 AND created_at >= '2026-12-01'` | ⚠️ partial | Uses `customer_id`; `created_at` is filtered after fetching the (few) rows for customer 42 |
| `customer_id IN (42, 43)` | ✅ per-value prefix | Planner runs one descent per `IN` value (also: `IN` + `ORDER BY` may need a sort) |

> **Rule to memorise:** *Equality columns first (in any order among themselves), then at most one range column, then the rest.* And the **leftmost-prefix rule**: a composite index only serves queries whose predicates start from the leftmost column.

Common interview question: *"We have indexes on (status) and (created_at) separately — why is (status, created_at) better?"* → Because a single combined tree prunes by both conditions at once; two single-column indexes force the engine into a bitmap AND/intersection of two row sets, or worse, using only one of them.

### Other index types worth naming (beyond the crash course)

| Type | Supports | Does not support | Notes |
|---|---|---|---|
| **B+ tree** (default everywhere) | Equality, range, `ORDER BY`, `MIN`/`MAX`, prefix `LIKE` | — | The workhorse |
| **Hash** | Equality only, `O(1)` average | Range, ordering, `LIKE`, prefix scans | PG: real hash indexes. MySQL: hash only on MEMORY tables as *the* index type. Collisions/rehash degrade under load; rarely chosen over B+ tree |
| **Covering** (not a structure, a design) | Index-only answers (§8) | — | Include the columns you select |
| **Partial** (PG, SQLite) | Same as B+ tree, **only for rows matching a predicate** | Queries not implying the predicate | `CREATE INDEX ... ON orders (created_at) WHERE status = 'PENDING'` — tiny index for a polling query |
| **Expression / functional** | `LOWER(email) = '…'`, `DATE(created_at)` | — | Fixes the "function kills index" problem (§10) |
| **Full-text / GIN-GiST** (PG) | `LIKE '%word%'`, JSONB containment, geospatial | — | Name-drop for depth; GIN powers `WHERE tags @> …` JSON queries |

---

## 10. Dense vs Sparse Indexes

Terminology from ordered-file theory (the source PDF lists them; beam theory exams still ask):

| | Dense index | Sparse index |
|---|---|---|
| Entries | **One entry per record** | **One entry per data block** (first key of each block) |
| Structure size | Large (one entry per row) | Small |
| Lookup | Index entry → row directly | Index entry → **block**, then scan within the block |
| Requirement | Works on any file (heap or sorted) | Requires data **physically sorted** by the indexed key (for the classic block-level version) |
| Used where | B+ tree leaves are effectively dense | Classic ISAM/ordered files; closest modern analogue: sparse *zone-map-like* structures, and the internal levels of a B+ tree (one separator per subtree/block) |

> **Nuance worth saying aloud:** A B+ tree deliberately mixes both — dense at the leaves (every key present), sparse/routing-only at internal levels (one separator per child subtree). That hybrid is *why* it is compact **and** fast.

---

## 11. When Indexes Hurt (and When the Planner Ignores Yours)

### 11.1 Write amplification

Every index is a second (third, fifth…) sorted structure that must be updated on every write:

```text
INSERT one row into orders with 3 secondary indexes:
  heap/clustered insert         → 1 page write path
  + index A insert              → descend + insert + possible page split
  + index B insert              → descend + insert + possible page split
  + index C insert              → descend + insert + possible page split
  = 4 structures maintained for 1 logical row
```

Plus WAL/binlogging of all of it. A write-heavy checkout/order-ingestion pipeline can easily spend more time maintaining indexes than storing data. Symptoms: insert latency climbs as you add indexes; buffer pool fills with index pages, evicting data pages.

### 11.2 Low-cardinality columns

Cardinality = number of *distinct* values. `status ∈ {PENDING, SENT, FAILED}` has cardinality 3. An index on it can only narrow the search to ~⅓ of the table — the planner will (rightly) ignore it for most queries and seq-scan instead. `order_id` (cardinality ≈ row count) is the opposite extreme and indexes beautifully.

> **Exception that proves the rule:** a **partial index** on `WHERE status = 'PENDING'` is excellent precisely because pending rows are rare — the partial index effectively stores only the 0.1% you poll for.

### 11.3 Small tables

A 50-row table fits in one page. A full scan reads 1 page; an index lookup reads index pages + the data page, *more* I/O. Planners know this and will scan. Adding indexes to tiny lookup tables (say, a `countries` table) is pure write/storage overhead.

### 11.4 Updating indexed columns & random inserts

- `UPDATE` of an indexed column = delete + insert in the index (and possibly a new heap version in PG). `UPDATE` of an unindexed column is far cheaper.
- **Random PK inserts** (UUIDs as PK) scatter across the clustered tree → page splits and poor leaf fill in InnoDB. Sequential `BIGINT AUTO_INCREMENT` PKs append at the right edge — the fastest insert pattern. (Trade-off: predictable IDs leak volume info — a real design discussion.)
- Oversized keys (huge `VARCHAR` indexed whole, or indexing a `TEXT` column) bloat the tree, cut fanout, and can exceed index key-length limits (InnoDB: 3072 bytes with DYNAMIC row format).

### 11.5 Sargability: predicates that defeat your index

An index can only help if the predicate is **sargable** (Search ARGument ABLE):

```sql
-- ❌ function wraps the column → cannot descend the tree on raw values
SELECT * FROM customers WHERE LOWER(email) = 'asha@example.com';
SELECT * FROM orders  WHERE DATE(created_at) = '2026-12-18';

-- ❌ implicit type conversion (customer email stored as VARCHAR, compared as number — shown with a phone column stored as text)
SELECT * FROM orders WHERE customer_phone = 9876543210;

-- ❌ leading wildcard: sorted order is useless from the middle
SELECT * FROM customers WHERE name LIKE '%sha';

-- ✅ rewrites / fixes
SELECT * FROM customers WHERE email = 'asha@example.com';               -- store normalized
SELECT * FROM orders  WHERE created_at >= '2026-12-18'
                            AND created_at <  '2026-12-19';              -- half-open range
SELECT * FROM orders  WHERE customer_phone = '9876543210';              -- match the type
CREATE INDEX ON customers (LOWER(email));                               -- expression index (PG)
```

> **Common interview trap:** "I created an index but the query is still slow — the optimizer isn't using it. Why?" Debug in this order: 1) predicate sargable? 2) selectivity sane? 3) statistics fresh (`ANALYZE`)? 4) is it actually cheaper — run `EXPLAIN ANALYZE` before blaming the planner.

---

## 12. Reading `EXPLAIN` (30-Second Interpreter Skill)

You do not need to master planner internals for technical interviews — you need to read three plans fluently.

```sql
EXPLAIN (ANALYZE, BUFFERS)   -- PostgreSQL: shows plan + actual rows/loops/time
SELECT * FROM orders WHERE order_id = 742001;
```

```text
Index Scan using orders_pkey on orders  (cost=0.43..8.44 rows=1 width=212)
  Index Cond: (order_id = 742001)
  Rows Removed by Filter: 0
 actual time=0.031..0.038 rows=1 loops=1
```

```sql
EXPLAIN ANALYZE
SELECT * FROM orders WHERE status = 'SENT';
```

```text
Seq Scan on orders  (cost=0.00..18451.00 rows=412300 width=212)
  Filter: (status = 'SENT')
  Rows Removed by Filter: 587700
 actual time=145.2..231.8 rows=412300 loops=1
```

| Plan node | Meaning | Good sign / bad sign |
|---|---|---|
| `Seq Scan` | Read every heap page, filter row by row | Fine for small tables/reports; **red flag** on a hot point lookup in a big table |
| `Index Scan` | Descend B+ tree → fetch heap/clustered rows per match | Point lookups and small ranges |
| `Index Only Scan` | Answered entirely from index (covering, PG) | Best case for dashboards/counts |
| `Bitmap Heap Scan` + `Bitmap Index Scan` | Index produces a bitmap of matching pages, heap visited page-by-page in order (PG strategy for medium selectivity) | Normal for "a few thousand rows" |
| `Rows Removed by Filter` | Rows read but discarded | Large numbers next to tiny `rows=` = missing/wrong index or non-sargable predicate |

MySQL dialect equivalents: `EXPLAIN` shows `type = ALL` (full scan ≈ Seq Scan), `ref`/`eq_ref` (index lookup), `range` (range scan); `EXPLAIN ANALYZE` (MySQL 8.0.18+) prints times and row estimates. Same intuition, different labels.

> **Interview move:** When asked "the API is slow, how do you debug?", answer: *"Reproduce the exact query, run `EXPLAIN ANALYZE`, check whether it's seq-scanning or fetching millions of rows, verify the predicate is sargable and statistics are current, then consider a covering/composite index — and re-run EXPLAIN to confirm the plan changed."* That chain is worth more than any definition.

---

## 13. File Organization: How Rows Are Physically Laid Out

File organization = the *placement* of records on disk/pages. Indexes are access paths **on top of** an organization; the organization decides what a scan costs and which queries are naturally cheap.

| Organization | Layout | Insert cost | Point lookup | Range scan | Full scan | Best for |
|---|---|---|---|---|---|---|
| **Heap file** | Records appended wherever there is free space; no order | O(1) append | Scan unless indexed | Scan (unless indexed) | Sequential pages | General OLTP default; append-heavy logs/events |
| **Sequential (sorted) file** | Records physically sorted by a key (e.g., `created_at`, `order_id`) | Expensive (shift/overflow pages) unless appending in key order | Binary search over blocks (~sparse index) | **Superb** — contiguous run | Sequential | Reporting, time-series appends, bulk loads in key order |
| **Hash file** | `hash(key)` → bucket/page holding the record | O(1) append to bucket (overflow chains possible) | **O(1)** average | ✗ hopeless | Read everything | Pure exact-match KV lookups (session store by token) |
| **Clustered organization** | Records that are frequently joined/filtered together are co-located on the same/adjacent pages | Complex (insert must find the cluster home) | Good via cluster key | Good within a cluster | Sequential | Join-heavy access by a clustering key |

### Reading the trade-offs

- **Heap** is the default for a reason: inserts never move existing rows, and MVCC updates (PG) append a new tuple version rather than rewriting in place. Its weakness — no order — is exactly what indexes compensate for. *Heap + B+ tree indexes* is the standard modern pairing.
- **Sequential/sorted** shines when the access pattern is time-ordered: partition files by day/hour, or append-only logs sorted by timestamp. Insertion "expense" disappears if you always insert at the end (the right edge of the tree/file) — which is why sequential BIGINT PKs and time-partitioned order tables work so well.
- **Hash file** is the storage-level version of a Redis-style lookup: unbeatable for `token → session`, disastrous the moment someone asks "all sessions created after 5 PM".
- **Clustered organization** (textbook sense — related records from *multiple tables* placed on the same block by a join key, e.g., an order and its items together): one page fetch serves a join. Cost: inflexible — data must be clustered by *one* key, inserts pay to find the right cluster, and reorganization is painful. Modern systems get most of the benefit more flexibly from a clustered *index* (InnoDB PK order) plus buffer-pool caching. **Vocabulary trap:** "clustered file organization" (multi-table co-location) ≠ "clustered index" (one table's PK order). Say which one you mean.

### Choosing by access pattern (the interview-ready table)

| Dominant access pattern | Choose | Why |
|---|---|---|
| Random writes + indexed point lookups (OLTP API) | Heap + B+ tree indexes (PG) / clustered PK (InnoDB) | Cheap appends, O(log n) lookups on any indexed column |
| Append + time-range scans (order history, event logs) | Sorted/partitioned by time + index on time | Range reads touch contiguous pages |
| Exact key→value only (sessions, cache by token) | Hash file / Redis | O(1), no wasted sorted structure |
| One hot join path (order + items always together) | Clustered layout on the join key | Join becomes local page reads |
| Bulk analytics over everything | Heap/columnar scans, no secondary indexes | Writes stay cheap; scans are sequential anyway |

---

## 14. Interview Traps & Misconceptions

> ⚠️ **Trap 1 — "The primary key is always the clustered index."**
> True in **InnoDB** (MySQL) and SQL Server if declared `CLUSTERED`. **False in PostgreSQL**, where the table is a heap and the PK is just a unique index — the heap has no key order. SQLite is its own case (rowid table; `WITHOUT ROWID` makes the PK the clustered key). The follow-up the interviewer wants: *"So what does that change?"* → secondary-index fetch in PG is index→TID→heap (direct), in InnoDB it's index→PK→second descent; updating a row in PG doesn't move it (new tuple version), in InnoDB an update to the PK physically relocates the row.

> ⚠️ **Trap 2 — "Put an index on every foreign key."**
> Tempting, often wrong. Decide by *direction of access*:
> - Querying child by parent (`orders WHERE customer_id = 42`) or joining parent→children → FK index on the child is essential.
> - Deleting/updating a parent must check for referencing children — without a child FK index that check is a full scan (this is why MySQL/InnoDB **auto-creates** an index on FK columns lacking one).
> - But **PostgreSQL does NOT auto-create FK indexes** — you add them where the query pattern needs them (and cascade-delete/parent-update performance usually justifies it).
> - Blindly indexing every FK on a write-heavy child table = pure write amplification for columns never filtered on. Index FKs that appear in `WHERE`/`JOIN` paths or integrity checks; skip (or justify) the rest.

> ⚠️ **Trap 3 — "Hash indexes are O(1), so they're strictly better than B+ trees."**
> O(1) *average*, for **equality only**. No range, no order, no `LIKE 'prefix%'`, no `MIN`/`MAX`, and degradation under collisions/rehashing. Real systems default to B+ trees; hash is a niche tool.

> ⚠️ **Trap 4 — "More indexes = faster queries."**
> Reads benefit only from indexes the planner will actually use (selectivity + sargability + fresh stats). Every extra index taxes every write and the buffer pool. Index count is a budget, not a checklist.

> ⚠️ **Trap 5 — "This column is in the WHERE clause, so Varchar-index it / index that boolean flag."**
> `is_active BOOLEAN` (cardinality 2): an index almost never helps except as a *partial* index when `false` rows are rare. Decide with cardinality + `EXPLAIN`, not by syntax position.

### How an interviewer probes deeper (the follow-up chain)

Expect this ladder on "What is an index?":

1. *"Why is a B+ tree 3 levels for a million rows?"* → fanout ≈ 100, capacity 100³ (§3). Do the arithmetic out loud.
2. *"Why B+ over B?"* → leaves linked, data only in leaves, higher fanout, range = sideways walk (§5–6).
3. *"My query filters on (status, created_at) but not customer — will index (customer_id, status, created_at) help?"* → leftmost-prefix says no; propose reordering or a (status, created_at) index (§9).
4. *"The query needs shipping_address too — how do you avoid heap fetches?"* → covering index / index-only scan trade-off (§8).
5. *"We added 6 indexes and inserts got slower. Explain, then fix."* → write amplification; audit usage (`pg_stat_user_indexes` / MySQL `performance_schema`), drop unused indexes (§11).
6. *"PostgreSQL or MySQL — does 'primary key = clustered' hold in both?"* → the Trap 1 answer, with double-lookup consequences.

---

## 15. Quick Comparison: Index Structures at a Glance

| Structure | Equality | Range / order | Extra storage | Writes | Typical use |
|---|---|---|---|---|---|
| B+ tree (default) | O(log₁₀₀ n) | ✅ | Every key once (+pointers) | Moderate (descend+insert) | OLTP point/range lookups |
| Hash | O(1) avg | ❌ | Key + pointer per entry | Cheap-ish (bucket insert) | Exact-match only; rarely chosen |
| Clustered (InnoDB PK) | O(log₁₀₀ n), row in leaf | ✅ | Is the table | Sequential PK = cheapest path | Table's primary access order |
| Covering B+ tree | Same as B+ | ✅ | Widest index (more columns) | Most expensive per index | Hot read queries (index-only) |
| Partial B+ tree | Same, on subset | ✅ within subset | Smallest possible | Cheapest (few rows indexed) | Polling/`WHERE status='PENDING'` patterns |

---

## Interview Q&A

**Q1. What is an index, and what does it cost you?**
An index is a sorted, separate structure mapping indexed values to row locations, turning a full scan into `O(log n)` page reads — typically 3–4 page touches even for millions of rows. The cost is storage plus slower writes, because every `INSERT`/`UPDATE`/`DELETE` must maintain every index. It also only helps if the planner chooses it, which depends on selectivity and fresh statistics.
*Go deeper:* the 1M-row page arithmetic in §1 and fanout/height math in §3.

**Q2. Why do databases use B+ trees instead of binary search trees or hashing?**
Fanout: a B+ tree node is a whole page holding ~100+ keys, so 100³ = 1M entries fit in 3 levels — about 3 page reads per lookup instead of ~20 for a binary tree. And unlike a hash index, a B+ tree is sorted and its leaves are linked, so it also serves ranges, `ORDER BY`, and prefix searches, not just equality.
*Go deeper:* B-tree vs B+ table in §5; range walkthrough in §6.

**Q3. Clustered vs non-clustered index — and is the PK always clustered?**
A clustered index stores the rows themselves in key order (one per table); a secondary index is a separate tree pointing to rows. In InnoDB (MySQL) the PK *is* the clustered index and secondary leaves store the PK, causing a "double lookup". In PostgreSQL the table is a heap and the PK is just a unique index — secondary lookups go index → TID → heap page directly. So no, "PK = clustered" is engine-specific, not universal.
*Go deeper:* §8 comparison table and covering-index escape hatch.

**Q4. You have an index on (customer_id, status, created_at). Which of these queries use it well: (a) `status='PENDING'` (b) `customer_id=42 AND created_at > X` (c) `customer_id=42 AND status='PENDING' AND created_at > X`?**
Only (c) fully — equality, equality, then range is the ideal composite pattern. (a) misses the leftmost column so the tree can't prune. (b) uses just the `customer_id` prefix and filters `created_at` after fetching customer 42's rows, which is fine if that set is small. Rule: equality columns first, then the range column, in leftmost-prefix order.
*Go deeper:* hit/miss table in §9.

**Q5. When would you *not* add an index?**
On tiny tables (a scan reads one page anyway), on low-cardinality columns like a 2–3 value `status` (the planner will ignore it, except as a partial index for the rare value), and on write-heavy tables where write amplification across many indexes costs more than the reads save. Also not on columns never used in filters/joins/sorts. Always validate with `EXPLAIN ANALYZE` before and after.
*Go deeper:* §11 — write amplification, cardinality, sargability failures.

**Q6. This query is still seq-scanning even though an index exists. What do you check?**
First, is the predicate sargable — no function wrapping the column (`LOWER(email)`), no type mismatch, no leading-`%` `LIKE`. Second, selectivity: if it matches 40% of the table, a seq scan is genuinely cheaper and forcing the index would slow it down. Third, statistics freshness (`ANALYZE`) and whether a covering/composite redesign is needed. Confirm with `EXPLAIN ANALYZE` rather than guessing.
*Go deeper:* §11.5 sargable fixes and §12 plan-reading table.

**Q7. How do heap, sequential, hash, and clustered file organizations differ in choosing?**
A heap appends rows unsorted — cheapest writes, scans for everything unindexed, the default behind indexes. A sequential file sorts records by a key — superb for ordered/range access, costly random inserts. Hashing gives O(1) average exact-match at the cost of any ordering. Clustered organization co-locates frequently joined records on the same pages so a join reads locally. You choose by dominant access pattern: OLTP → heap + B+ indexes; time-ordered logs → sorted/partitioned; pure KV → hash.
*Go deeper:* §13 trade-off and access-pattern tables — note textbook "clustered organization" ≠ "clustered index".

**Q8. We poll a large orders table for `status='PENDING'` every few seconds. How do you make that fast without hurting order ingestion?**
Make pending rare and indexed narrowly: a partial index `ON orders (created_at) WHERE status = 'PENDING'` (PostgreSQL) — tiny, cheap to maintain since fulfilled/cancelled rows never enter it, and each poll reads only pending rows in time order. Pair it with a covering design if the poller only needs `order_id`/`customer_id`, so it's index-only. Avoid a fat full-table index on `status` (cardinality 3) combined with several wide indexes that tax every insert.
*Go deeper:* partial + covering indexes in §8–9; cardinality exception in §11.2.

---

## Self-check (cover and recall)

- [ ] I can state the 1M-row page arithmetic: ~40 rows/page → ~25,000 pages scanned vs ~3–4 pages via index.
- [ ] I can derive the height: fanout 100 → height 3 ≈ 1M keys, height 4 ≈ 100M keys, and say why search cost is ~3 page reads.
- [ ] I can draw a mini B+ tree and walk a point lookup and a `BETWEEN` range (descend once, then follow sibling leaf pointers).
- [ ] I can explain B-tree vs B+ tree in one breath: data only in leaves, separator copies internally, linked leaves for ranges.
- [ ] I can explain InnoDB clustered PK + "double lookup" vs PostgreSQL heap + TID, and define a covering/index-only scan.
- [ ] I can apply the leftmost-prefix rule: classify hit/partial/miss queries for a (customer_id, status, created_at) index without hesitation.
- [ ] I can name three situations where an index hurts: write amplification, low cardinality (≈3-value status), small tables — plus one where a partial index rescues a low-cardinality case.
- [ ] I can list three non-sargable predicate shapes (function-wrapped column, type mismatch, leading-`%` LIKE) and one fix for each.
- [ ] I can read `Seq Scan` vs `Index Scan` vs `Index Only Scan` in `EXPLAIN ANALYZE` output and decide whether the plan is a bug or correct selectivity behaviour.
- [ ] I can distinguish heap / sequential / hash / clustered file organization and pick one per access pattern (OLTP, time-ordered logs, exact KV, clustered joins).
- [ ] I can answer the two classic traps correctly: "PRIMARY KEY always clustered?" (InnoDB yes, PostgreSQL no) and "index every FK?" (only where join/filter/integrity-check paths need it; MySQL auto-creates, PostgreSQL does not).
