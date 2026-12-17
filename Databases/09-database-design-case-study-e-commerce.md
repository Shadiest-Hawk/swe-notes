# 09. E-Commerce Design Case Study

> Based on LEC-3, LEC-4 and LEC-8 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) (ER model, extended ER features, and the ER→relational transform used as the method here), with the e-commerce worked example from Part 18 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf)

> **Interview TL;DR:** A design question is not "recite a schema" — it is a method: state assumptions, list requirements, turn nouns into entities, fix cardinalities, resolve every M:N with a junction table, choose keys/FKs and `ON DELETE` behaviour, add constraints, then check normal forms. For e-commerce that method gives `Customer, Category, Product, Address, Orders, OrderItem` — with `OrderItem` as the junction between Orders and Products, carrying `quantity` and a **price snapshot** `unit_price` so history survives later price changes. Money is `DECIMAL`, never `FLOAT`; a checkout is one transaction; and follow-ups (discounts, variants, soft delete, multiple addresses) are small, named deltas — not a redesign.

---

## 1. The Method (Use This for Every Design Question)

Learners often lose design rounds not on SQL syntax but on jumping straight to `CREATE TABLE`. Interviewers judge the *order of reasoning*. Run these six steps out loud, in this order:

```text
1. REQUIREMENTS   What must the system do / store / guarantee?  -> state assumptions
2. ENTITIES       Which nouns are real-world objects?           -> tables
3. RELATIONSHIPS  1:1, 1:N, M:N between entities?               -> FKs / junctions
4. KEYS + FKs     How is each row identified? What references?  -> PK / FK / UNIQUE
5. CONSTRAINTS    What must NEVER be true in the data?          -> NOT NULL, CHECK...
6. NORMALIZE      Would flattening create redundancy/anomalies? -> split until 3NF*
```

\* Step 6 is a *check*, not a ritual: you decompose until 3NF, then deliberately re-introduce a snapshot only for true historical facts (price/address at purchase time — Section 8).

> **5-line refresher (assuming you have done SQL basics):** An *entity* is a thing you store facts about; it becomes a *table*, one row per thing. A *primary key (PK)* uniquely identifies a row. A *foreign key (FK)* in one table points at the PK of another, and the DBMS rejects a value with no matching parent (referential integrity). `1NF` = atomic values only; `2NF` = no partial dependency on part of a composite key; `3NF` = no transitive dependency through a non-key attribute. That is all you need for this note.

### How an interviewer probes deeper (the follow-up chain)

A good interviewer rarely stops at the first schema. Expect this ladder — each rung tests one decision you just made:

```text
Rung 1  "Walk me through your tables."              -> steps 2-4 above
Rung 2  "Why is OrderItem separate? Can't Orders    -> M:N resolution + quantity
         hold product_id?"
Rung 3  "Product price changes next month. What    -> price snapshot
         does last month's bill show?"
Rung 4  "Two customers buy the last unit at once."  -> transaction + stock check
Rung 5  "Add discounts / variants / returns."       -> schema deltas (Section 11)
Rung 6  "Delete a product. Now what happens to      -> ON DELETE RESTRICT vs CASCADE
         old orders?"
```

If you can climb rungs 2–4 unprompted, you sound like someone who has *built* checkout, not memorised it.

---

## 2. Step 1 — Requirements and Explicit Assumptions

**Never design silently.** Say your assumptions first; a wrong-but-stated assumption is defensible, a silent one is a trap.

### Functional requirements (what the app does)

1. A customer registers, browses products by category, and places an order for **one or more products, each with a quantity**.
2. The business tracks each order's lifecycle: `Pending → Confirmed → Shipped → Delivered`, or `Cancelled`.
3. The business tracks current catalogue price and available stock per product.
4. A customer may save **multiple addresses** and pick one per order.
5. Past orders must remain **exactly as they were** even if prices/products/addresses later change.

### Assumptions (say these out loud)

| # | Assumption | Why it matters / what it rules out |
|---|---|---|
| A1 | Single seller, single currency (INR) | No `seller_id`, no `currency`/`exchange_rate` columns yet |
| A2 | Products are simple: one price, one stock count | No variants in v1 — added as a delta in Section 11 |
| A3 | Registered customers only; no guest checkout | Every order has a `customer_id` (`NOT NULL`) |
| A4 | Payment is handled by an external gateway | We store a `payment_status`/reference at most — no card data, ever |
| A5 | One delivery address per order | `Orders.shipping_address_id` + snapshot (Section 8) |
| A6 | Relational DB (MySQL/PostgreSQL), OLTP workload | Normalised 3NF; analytics warehouses are a later, separate concern |
| A7 | Orders/products are never hard-deleted once used | History is a legal/financial record → `RESTRICT` deletes |

> **Trap — requirements you invent:** Adding wallets, recommendations, reviews and warehouse shards in minute one signals you cannot scope. Design the v1 in front of you; *name* the extensions as follow-ups.

---

## 3. Step 2 — Nouns to Entities and Attributes

Scan the requirements for nouns that (a) exist independently, (b) need their own facts stored, (c) are referenced by other things. Verbs are relationships, not tables.

| Noun in requirements | Entity? | Attributes (first draft) | Why separate |
|---|---|---|---|
| customer | ✅ `Customer` | name, email, phone, created_at | Exists before any order; referenced by orders |
| category | ✅ `Category` | name | Many products share one; avoids repeating text |
| product | ✅ `Product` | name, description, price, stock, category | Exists in catalogue with zero orders |
| address | ✅ `Address` | street, city, state, pin, is_default | A customer has *many*; each has own lifecycle |
| order | ✅ `Orders` | date, status, customer, shipping address | One purchase event, many line items |
| order line ("2× shoes in this order") | ✅ `OrderItem` | quantity, unit_price | **Belongs to an order AND a product** — see Section 4 |
| payment | ❌ v1 | — | External gateway (A4); add `Payment` only if asked |
| discount / variant / review | ❌ v1 | — | Named follow-ups (Section 11), not v1 |
| city / state | ❌ | — | Free text is fine at this scale; a lookup table only if reporting demands codes |

**Rule of thumb:** if a noun gets its own identity referenced elsewhere ("this order's customer", "this product's category"), it is a table, not a column. If it is just a label repeated verbatim, it belongs to its parent row.

### Attribute kinds in this case (LEC-3) — and what each kind becomes in tables (LEC-8)

Not every noun is an entity; first classify *attributes* correctly, because LEC-8 gives each kind a different relational fate:

| Attribute kind (LEC-3) | Example here | Relational fate (LEC-8) |
|---|---|---|
| Simple, single-valued | `product_id`, `price`, `stock_quantity` | A column directly in the owning table |
| Composite (divisible; you may refer to whole or a part) | `Address` = street + city + state + PIN; a person's name | **Do not store one blob** — one column per component (`address_street`, `address_city`, …). Referencing only the whole is then just "select all components" |
| Multivalued (more than one value per entity, possibly with limits) | A customer with *two phone numbers*; a product with several photos | **A new table** named for the attribute, PK = `{owner FK, value}` — e.g. `CustomerPhone(customer_id, phone)` with PK `(customer_id, phone)`, exactly like LEC-8's `DependentName(emp_id, dname)`. Our v1 keeps a single optional `phone` column only because assumption A3/v1 scope says one contact number; the moment "many phones" is a requirement, this table appears |
| Derived (computed from other attributes) | `age` from date-of-birth; **order total** from `SUM(quantity × unit_price)` | **Not stored as a base column** (LEC-8: "derived attributes are not considered in the tables") — compute it on read. Storing it is denormalisation, allowed only as a transactional cache (§9) |

> **Trap — comma-lists are a multivalued-attribute smell:** `product_ids = "10,11"` or `phones = "98…,97…"` in one cell breaks atomicity (1NF) and every rule above. Multivalued facts get rows, not punctuation.

---

## 4. Step 3 — Relationships, Cardinalities, and the M:N Junction

### 4.1 The cardinalities (read them as sentences)

```text
Customer  1 ───────< N  Orders        "a customer places many orders"
Customer  1 ───────< N  Address       "a customer saves many addresses"
Category  1 ───────< N  Product       "a category contains many products"
Orders    1 ───────< N  OrderItem     "an order has many line items"
Product   1 ───────< N  OrderItem     "a product appears on many orders"
Orders    N ───────> M  Product       "an order contains many products,
                                       a product is in many orders"  <- M:N!
```

ASCII ER sketch:

```text
        ┌────────────┐ 1      N ┌────────┐ 1        N ┌──────────┐
        │  Customer  │─────────<│ Orders │───────────<│ OrderItem│
        └─────┬──────┘          └───┬────┘            └────┬───┬─┘
              │ 1                   │ N                    │   │ N
              │                     │ shipping_address     │   │
              │ N                   v                      │   └──────┐
        ┌─────┴──────┐          ┌────────┐                 │ quantity │
        │  Address   │          │  Product│<────────────────┘ unit_price
        └────────────┘          └───┬────┘
                                    │ N
                                    v 1
                               ┌─────────┐
                               │ Category│
                               └─────────┘
```

### 4.2 Resolving M:N — why `OrderItem` exists (the heart of this case)

A relational table cell holds **one atomic value** (1NF). You therefore *cannot* put many products in one order row, and you cannot put many orders in one product row. The standard fix: a **junction (bridge) table** whose rows are the *pairings*, carrying facts about that pairing:

- `OrderItem` starts life as the **M:N relationship set** Orders↔Product, promoted to its own table because it carries descriptive attributes — in LEC-4 terms this is **aggregation**: treating a relationship as a higher-level entity when you need facts *about the pairing itself* (and, later, relationships *to* that pairing, e.g. returns in §11.5). Precision worth stating aloud: a pure **weak entity** (LEC-3: cannot be uniquely identified by its own attributes, depends on a strong entity for existence) maps per LEC-8 to composite PK `{owner FK + partial discriminator}` — `(order_id, product_id)` fits that reading if a line is identified only *within* its order. The moment we add a surrogate `order_item_id` (§5), relationally it behaves as an associative entity with its own key; both readings produce the same junction table, so say which one you mean instead of using "weak" loosely.
- Attributes of the *relationship itself* — `quantity`, `unit_price` — live here, not on `Orders` (that's per-order) and not on `Product` (that's per-product, and *current* price, not the price charged).

### 4.3 Worked example, stepped row by row

Seed data:

```text
Customer                     Product
customer_id | full_name      product_id | product_name     price
----------- 1 | Asha         ----------- 10 | Running Shoes 2999.00
            2 | Vikram                    11 | Gym Bag       999.00
```

One real event: **Order #500** — Asha buys **2 × shoes, 1 × bag**.

```text
Orders                                  OrderItem
order_id | customer_id | status        order_item_id | order_id | product_id | quantity | unit_price
--------- ● 500      | 1 (Asha)  | Pending  ──►  1  |   500    |    10      |    2     | 2999.00
                                                2  |   500    |    11      |    1     |  999.00
```

Step through it:

1. Asha already exists → **no new Customer row**; `Orders.customer_id = 1` *references* her.
2. Checkout inserts **one** `Orders` row (500) — the purchase *event*.
3. Checkout inserts **two** `OrderItem` rows, one per distinct product. The same product again in a later order is simply more rows pointing at the same `product_id` — no duplication of product facts.
4. Order total is **derived, never typed in**: `2×2999.00 + 1×999.00 = 6997.00` via `SUM(quantity * unit_price)`.

Now Vikram orders 1 × shoes (#501):

```text
OrderItem:  (3 | 501 | 10 | 1 | 2999.00)     <- reuses product_id 10 again
```

Nothing about the shoe was copied. That is the whole point of normalisation, made visible.

### 4.4 Participation constraints: total vs partial (LEC-3)

Cardinality says *how many on the far side*; **participation** (minimum cardinality) says whether an entity *must* appear in the relationship at all. **Total participation:** every entity of that set is in at least one relationship instance. **Partial:** some may have none. Read the arrow from the entity that must exist:

| Relationship | Participation | Enforced by |
|---|---|---|
| `Orders` in `places` (→ `Customer`) | **Total** — an order without a customer is nonsense | `Orders.customer_id NOT NULL` + FK |
| `Customer` in `places` | Partial — a registered customer may never order | no constraint (absence of rows is fine) |
| `OrderItem` in its order/product links | **Total on both sides** — a line cannot exist without its order and product | both FKs `NOT NULL` |
| `Product` in "is ordered" | Partial — catalogue products may have zero orders | nothing to enforce; this is why the flat mega-table (§7) fails: it cannot store an unordered product |
| `Address` in `Customer`'s book | Total w.r.t. customer; `Customer` partial (a new account may have no address yet) | `Address.customer_id NOT NULL` + FK |
| `Product` in `Category` | Partial in v1 (`category_id` nullable = temporarily uncategorised) | nullable FK; tightening to total = `NOT NULL` is a one-word business decision |

Weak entities always have **total participation** toward their owner (LEC-3) — that is the formal version of "`OrderItem` is meaningless without its order."

### 4.5 The formal ER→relational mapping (LEC-8), checked against this schema

LEC-8 converts an ER diagram to relations rule by rule. Run your diagram through the same checklist before writing DDL:

| ER construct | LEC-8 rule | Where it lands here |
|---|---|---|
| Strong entity | Own table; entity PK becomes relation PK; FKs added for relationships | `Customer`, `Category`, `Product`, `Address`, `Orders` |
| Weak entity | Own table; owner's PK added as FK; relation PK = `{FK + partial discriminator}` | `OrderItem` under the composite-PK reading: `(order_id, product_id)` (§5 discusses the surrogate alternative) |
| Single-valued attribute | A column | `price`, `stock_quantity`, `quantity`, … |
| Composite attribute | One column per component; the composite itself is not stored | `Address` components; the `ship_*` snapshot columns on `Orders` (§8.2) |
| Multivalued attribute | New table named for the attribute; PK = `{owner FK + value}` | Only if "many phone numbers" becomes a requirement (§3 table) — `CustomerPhone(customer_id, phone)` |
| Derived attribute | Not considered in the tables (computed) | Order total = `SUM(quantity × unit_price)` (§9) |
| 1:N relationship | FK placed on the **N side**, referencing the 1 side's PK | `Product.category_id`, `Address.customer_id`, `Orders.customer_id`, `OrderItem.order_id/product_id` |
| M:N relationship | New relation: PKs of both participants as FKs + descriptive attributes of the relationship | `OrderItem(order_id, product_id, quantity, unit_price)` — identical to the aggregation rule: "table of the relationship set, including PKs of the participating entity sets plus any descriptive attribute" |
| Generalisation | Method 1 (default): superclass table + one table per subclass carrying the superclass PK + subclass attributes. Method 2 (no superclass table) **only if disjoint and complete**, else values duplicate or entities become unrepresentable | §11.6 — if product types ever specialise |

Correcting a common oversimplification: "M:N → junction table" is not a folk tip; it falls out of *atomicity* (a cell holds one value) plus the aggregation rule above. And "weak entity → composite PK" is a *choice of identity*, not a law that every junction must keep — §5.

---

## 5. Step 4 — Keys and Foreign Keys

| Table | Primary key | Foreign keys (→ parent) | Natural unique constraints |
|---|---|---|---|
| `Customer` | `customer_id` (surrogate) | — | `email` UNIQUE (login identity) |
| `Category` | `category_id` | — | `category_name` UNIQUE (optional, prevents "Shoes"/"shoes" dupes) |
| `Product` | `product_id` | `category_id` → `Category` | `sku` UNIQUE (business identifier) |
| `Address` | `address_id` | `customer_id` → `Customer` | — |
| `Orders` | `order_id` | `customer_id` → `Customer`; `shipping_address_id` → `Address` | — |
| `OrderItem` | `order_item_id` **or** composite `(order_id, product_id)` | `order_id` → `Orders`; `product_id` → `Product` | composite pair UNIQUE either way |

**Surrogate vs composite PK for `OrderItem` — a favourite follow-up:**

- Composite PK `(order_id, product_id)` is textbook-pure: it *enforces* "same product twice in one order = one line with summed quantity", and needs no extra column.
- A surrogate `order_item_id` is pragmatic: APIs/ORMs prefer a single-column id, and a return/refund later may need to reference *that returned line* specifically.
- Either is defensible if you state the trade-off. What is **not** defensible: no uniqueness at all, allowing two rows `(500, 10)` that must later be merged by hand.

**Naming note:** `Orders` is a somewhat reserved-ish word in some engines (MySQL allows it unquoted; it is safer quoted), and many teams use singular table names throughout. Pick one convention and be consistent — interviewers notice.

---

## 6. Step 5 — Constraints: What Must Never Be True

Translate every requirement sentence into an enforceable rule:

| Requirement sentence | Constraint | Where |
|---|---|---|
| "Every customer needs a login email, once" | `email ... UNIQUE NOT NULL` | `Customer` |
| "A product must cost something positive" | `CHECK (price > 0)` | `Product` |
| "Stock can't go negative" | `CHECK (stock_quantity >= 0)` | `Product` (see §9 race caveat) |
| "You can't order 0 or −3 shoes" | `CHECK (quantity > 0)` | `OrderItem` |
| "An order belongs to a real customer" | FK + `NOT NULL` | `Orders.customer_id` |
| "Status is one of our five states" | `CHECK (status IN (...))` | `Orders` |
| "Money must be exact" | `DECIMAL(10,2)` **not** `FLOAT/DOUBLE` | everywhere money appears |

> ⚠️ **Common interview trap — `FLOAT` for money:** `FLOAT/DOUBLE` are binary fractions: `0.1 + 0.2 ≠ 0.3` exactly, so totals drift by paise and reconciliation fails. `DECIMAL(p,s)` stores base-10 exact values. `price = 19.99` is precisely why `DECIMAL` exists. (Some systems store integer *paise/cents* — also exact — but `DECIMAL` is a sound default for interviews.)

**Status: `CHECK` vs `ENUM` vs lookup table**

| Approach | MySQL | PostgreSQL | Trade-off |
|---|---|---|---|
| `VARCHAR + CHECK (status IN (...))` | ✅ (CHECK enforced since 8.0.16) | ✅ | Portable, easy to extend via `ALTER` |
| `ENUM('Pending',...)` | ✅ native | ❌ PG has its own `CREATE TYPE ... AS ENUM` | MySQL: adding a value later needs `ALTER`; ordering bugs possible |
| `OrderStatus` lookup table + FK | ✅ | ✅ | Most normalised; overkill until statuses need attributes (e.g. label, sort order) |

Say: *"I'll use `VARCHAR` + `CHECK` — portable across MySQL/Postgres, and I'll promote it to a lookup table the day statuses need their own metadata."* That one sentence covers dialect awareness.

---

## 7. Step 6 — Normalisation Check: What Breaks If You Flatten?

Now prove your schema earns its tables. Imagine the beginner design — **one mega-table**:

```text
OrdersFlat(order_id, order_date, status,
           customer_id, customer_name, customer_email, customer_phone,
           product_id, product_name, product_price, product_category, quantity)
PK = (order_id, product_id)
```

With sample rows:

```text
order_id | customer_name | customer_email     | product_name   | product_price | qty
--------- 500      | Asha       | asha@x.com       | Shoes        | 2999.00       | 2
          500      | Asha       | asha@x.com       | Gym Bag      |  999.00       | 1
          502      | Asha       | asha@x.com       | Shoes        | 2999.00       | 1
          503      | Vikram     | vikram@x.com     | Shoes        | 3100.00       | 1  <- price changed
```

### Functional dependencies (FDs) and which normal form each violation breaks

| FD | Meaning | Violation | Consequence in the flat table |
|---|---|---|---|
| `customer_id → customer_name, customer_email, customer_phone` | Name/email/phone are determined by customer alone | **2NF** — `(order_id, product_id)` is the PK, yet these depend on *part* of the data (the customer), not the whole key | `asha@x.com` repeated on every row; change her email → update 3 rows, miss one → two "different" Ashas |
| `product_id → product_name, product_price, product_category` | Product facts determined by product alone | **2NF** (partial dependency on part of composite key) | `Shoes / 2999.00` copied per order line; catalogue update must hunt every row |
| `order_id → customer_id → customer_email` | Chain through non-key `customer_id`: the order determines the customer, the customer determines the email | **3NF** — transitive dependency: non-key `customer_id` determines non-key facts | Same update anomaly, one level removed (likewise `category_id → category_name` if category names were stored on Product rows) |
| `order_id → order_date, status, customer_id` | Order facts determined by order alone | **2NF/3NF** in the flat key `(order_id, product_id)` | "Pending" repeated per line; cancelling an order updates N rows, partially → half-cancelled order |

### The three anomalies, concretely

| Anomaly | Example with the flat table |
|---|---|
| **Insert** | A new product with no orders cannot be stored — there is no row to put it in without inventing a fake order |
| **Update** | Asha changes email: 3 rows to fix; miss one → inconsistency. Shoes go ₹2,999 → ₹3,100: every historical row either changes (falsifying history!) or disagrees with the catalogue |
| **Delete** | Deleting order #502 (Asha's only shoes order) deletes the fact that Shoes cost ₹2,999 and belong to sportswear |

Decomposing along exactly those FDs yields the six tables in Section 4: each non-key attribute now depends on **the whole key of its own table, and nothing but that key**. That sentence, said precisely, is the 3NF definition applied live. (BCNF footnote: `Customer.email → customer_id` would also be a candidate key, so our `Customer` table is BCNF too — no overlapping-candidate-key trap arises here.)

> ⚠️ **Misconception to correct:** "Normalised = never repeat any value anywhere." False — `OrderItem.unit_price` *deliberately* repeats the price, and Section 8 explains why that repetition is correct, not redundancy.

---

## 8. The Two Deliberate "Copies": Price and Address Snapshots

This is the nuance that separates a memorised schema from a designed one.

### 8.1 `OrderItem.unit_price` — price at purchase time

`Product.price` is the **current catalogue truth** — it changes. An order is a **historical record** — a bill, a tax document, a refund basis. If `OrderItem` only pointed at `Product`, then raising shoes to ₹3,100 would rewrite order #500's bill from ₹6,997 to ₹7,199. Absurd.

```text
Product.price        = 3100.00   (today, mutable)
OrderItem.unit_price = 2999.00   (copied at checkout, immutable)
```

This is **not** a normalisation violation: `unit_price` is a fact about the *order line event*, not about the product. It depends on the whole `OrderItem` key. Same logic, same justification as a bank statement keeping the balance *at transaction time*.

### 8.2 Shipping address — FK link plus snapshot

If `Orders` only stores `shipping_address_id → Address`, and Asha later *edits* that address (moved house), order #500's delivery record silently changes. Two standard fixes:

1. **Snapshot columns** on `Orders`: `ship_street, ship_city, ship_state, ship_pin` copied at checkout (simple, invoice-friendly); or
2. **Immutable address rows**: never `UPDATE` an `Address`; edits create a new row (append-only correctness, more design discipline demanded).

For an interview answer, option 1 is simplest to defend: *"Checkout copies the address onto the order, like the price snapshot — addresses are history too."* Keep `Address` (the customer's address book) *and* optionally `shipping_address_id` for traceability back to the chosen book entry.

---

## 9. Full Schema (Improved from the Source) with `ON DELETE` Justified

Source schema (Part 18) gave `Customer, Category, Product, Orders, OrderItem, Address` with basic FKs and no `ON DELETE` clauses, no SKU, no `CHECK`s on status, and no address link from orders. The version below keeps that skeleton and improves it where justified. Dialect: MySQL 8 syntax (`AUTO_INCREMENT`); PostgreSQL equivalents noted after.

```sql
CREATE TABLE Customer (
    customer_id INT AUTO_INCREMENT PRIMARY KEY,
    full_name   VARCHAR(150) NOT NULL,
    email       VARCHAR(100) NOT NULL UNIQUE,
    phone       VARCHAR(15),
    created_at  TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE Category (
    category_id   INT AUTO_INCREMENT PRIMARY KEY,
    category_name VARCHAR(100) NOT NULL UNIQUE
);

CREATE TABLE Product (
    product_id     INT AUTO_INCREMENT PRIMARY KEY,
    sku            VARCHAR(50) NOT NULL UNIQUE,
    product_name   VARCHAR(200) NOT NULL,
    description    TEXT,
    price          DECIMAL(10,2) NOT NULL CHECK (price > 0),   -- exact money
    stock_quantity INT NOT NULL DEFAULT 0 CHECK (stock_quantity >= 0),
    category_id    INT,
    FOREIGN KEY (category_id) REFERENCES Category(category_id)
        ON DELETE SET NULL       -- deleting a category shouldn't delete products
);

CREATE TABLE Address (
    address_id INT AUTO_INCREMENT PRIMARY KEY,
    customer_id INT NOT NULL,
    street     VARCHAR(200) NOT NULL,
    city       VARCHAR(100) NOT NULL,
    state      VARCHAR(100),
    pin_code   VARCHAR(10) NOT NULL,
    is_default BOOLEAN NOT NULL DEFAULT FALSE,
    FOREIGN KEY (customer_id) REFERENCES Customer(customer_id)
        ON DELETE CASCADE        -- address book dies with the customer account
);

CREATE TABLE Orders (
    order_id            INT AUTO_INCREMENT PRIMARY KEY,
    customer_id         INT NOT NULL,
    shipping_address_id INT,                       -- which book entry was chosen
    ship_street         VARCHAR(200),               -- snapshot at checkout (Sec. 8.2)
    ship_city           VARCHAR(100),
    ship_state          VARCHAR(100),
    ship_pin_code       VARCHAR(10),
    order_date          TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    status VARCHAR(20) NOT NULL DEFAULT 'Pending'
        CHECK (status IN ('Pending','Confirmed','Shipped','Delivered','Cancelled')),
    FOREIGN KEY (customer_id) REFERENCES Customer(customer_id)
        ON DELETE RESTRICT       -- a customer with orders is a financial record
);

CREATE TABLE OrderItem (
    order_item_id INT AUTO_INCREMENT PRIMARY KEY,
    order_id      INT NOT NULL,
    product_id    INT NOT NULL,
    quantity      INT NOT NULL CHECK (quantity > 0),
    unit_price    DECIMAL(10,2) NOT NULL CHECK (unit_price >= 0),  -- snapshot!
    UNIQUE (order_id, product_id),   -- one line per product per order
    FOREIGN KEY (order_id) REFERENCES Orders(order_id)
        ON DELETE CASCADE,        -- line items are meaningless without the order
    FOREIGN KEY (product_id) REFERENCES Product(product_id)
        ON DELETE RESTRICT        -- can't erase a product that history cites
);

-- PG/MySQL note: MySQL InnoDB auto-indexes FK columns; PostgreSQL does NOT,
-- so in PG add:  CREATE INDEX ON OrderItem(order_id);  -- and on product_id,
-- Orders(customer_id), Product(category_id) for JOIN/lookup speed.
```

### `ON DELETE` — decision table (answer this table, rung 6 is free)

| FK | Behaviour | One-line justification |
|---|---|---|
| `Product.category_id → Category` | `SET NULL` | Category renamed/removed ≠ product ceases to exist; keep product, lose label (`category_id` nullable) |
| `Address.customer_id → Customer` | `CASCADE` | Weak entity: address book has no meaning without its owner |
| `Orders.customer_id → Customer` | `RESTRICT` | Order history is a financial record; block deleting a customer who has bought |
| `OrderItem.order_id → Orders` | `CASCADE` | Line items are weak (part of order); delete order ⇒ delete lines |
| `OrderItem.product_id → Product` | `RESTRICT` | Opposite case: product is strong/catalogue; deleting it would orphan billed history. Use *soft delete* instead (Section 11) |

> ⚠️ **Common interview trap:** "`CASCADE` everywhere is clean." It is clean until deleting one `Product` silently erases ten thousand billed `OrderItem` rows. Default mindset: `RESTRICT` for anything history references; `CASCADE` only for true weak children.

### Dialect notes worth one breath

- **PostgreSQL:** `INT AUTO_INCREMENT` → `INT GENERATED BY DEFAULT AS IDENTITY` (or `SERIAL`); `BOOLEAN` works as-is; `CREATE INDEX` on FK columns is your job (above).
- **MySQL:** `CHECK` constraints are *parsed but ignored* before 8.0.16 — a real-world gotcha; on older MySQL the same rule must live in app code/triggers. Postgres enforces `CHECK` always.
- **`DECIMAL(10,2)`**: unaudited upper bound ₹99,999,999.99 — plenty for one item; say so if asked "why 10,2?"

### The checkout operation (why design + transaction belong together)

```sql
START TRANSACTION;
  INSERT INTO Orders (customer_id, shipping_address_id, ship_city, ...)
  VALUES (1, 7, 'Pune', ...);                       -- order_id = 500
  INSERT INTO OrderItem (order_id, product_id, quantity, unit_price)
  VALUES (500, 10, 2, 2999.00), (500, 11, 1, 999.00);  -- price snapshot copied here
  UPDATE Product SET stock_quantity = stock_quantity - 2
   WHERE product_id = 10 AND stock_quantity >= 2;     -- conditional decrement
COMMIT;  -- all-or-nothing: no order without items, no items without stock move
```

> **Nuance:** `CHECK (stock_quantity >= 0)` is a safety net, not a concurrency solution. Two simultaneous checkouts can both *read* stock 1 and both try to decrement — the conditional `UPDATE ... WHERE stock_quantity >= qty` (or row locks) is what actually prevents oversell. Saying this unprompted is a strong interview signal.

### Derived totals — store or compute?

Default: **compute** `SUM(quantity * unit_price)` — no update anomaly, single source of truth. Storing `Orders.total_amount` is denormalisation: faster reads, but every item change must maintain it inside the same transaction, or it drifts. If you store it, say: *"…maintained transactionally at checkout, and treated as a cache, never the source of truth."* (High-read scale may justify it later; v1 computes.)

---

## 10. Common Design Mistakes (Name Them Before the Interviewer Does)

| Mistake | Why it breaks | Fix in this schema |
|---|---|---|
| Comma-separated lists: `product_ids = "10,11"` in `Orders` | Violates 1NF; can't FK, can't `JOIN`, can't `SUM`, can't enforce stock | `OrderItem` junction rows |
| Money as `FLOAT/DOUBLE` | Binary rounding: `0.1+0.2 ≠ 0.3`; paise-level drift in bills | `DECIMAL(10,2)` |
| No FKs ("app will check") | API bug/cron/manual SQL creates orphans; integrity depends on every caller remembering | FKs + `RESTRICT` on history |
| One mega-table for everything | Insert/update/delete anomalies (Section 7) | Decompose by FDs to 3NF |
| Storing derived totals as truth | Drift when any writer forgets to maintain it | `SUM(...)` computed; or transactional cache |
| Free-text `status = "pendng"` | Typos become states; reports silently lose rows | `CHECK (status IN (...))` |
| No `UNIQUE` on email/SKU | Duplicate accounts/products; login ambiguity | `UNIQUE` constraints |
| Hard-deleting referenced products/customers | History orphaned or cascade-erased | `RESTRICT` + soft delete (Section 11) |
| Referencing live `Product.price` for old bills | Price change rewrites history | `unit_price` snapshot |
| Storing only `shipping_address_id` (no snapshot) | Editing address book rewrites past deliveries | Snapshot columns on `Orders` |

---

## 11. Follow-Up Probes: Schema Deltas (Not Redesigns)

The interview skill here is *minimal, additive change*. For each probe, change as little as possible and say what you deliberately did **not** change.

### 11.1 "Add discounts" — order-level coupon + line-level rule of thumb

```sql
CREATE TABLE Coupon (
    coupon_id   INT AUTO_INCREMENT PRIMARY KEY,
    code        VARCHAR(30) NOT NULL UNIQUE,
    discount_pct DECIMAL(5,2) NOT NULL CHECK (discount_pct BETWEEN 0 AND 100),
    -- validity window / active flag omitted for brevity
);

ALTER TABLE Orders ADD COLUMN coupon_id INT NULL,
  ADD FOREIGN KEY (coupon_id) REFERENCES Coupon(coupon_id) ON DELETE SET NULL;
```

Decisions to state: discount is recorded **on the order** (its `coupon_id` + computed payable), while `unit_price` snapshot stays the *undiscounted* billed price — payable total = `SUM(qty*unit_price) × (1 − pct/100)`, computed or transactionally cached. If discounts become per-product/per-customer rules rather than coupons, that is a `DiscountRule` table — a new feature, not a v1 correction. A per-line `discount_amount` snapshot column is the variant if finance needs line-level reporting.

### 11.2 "Multiple addresses?" — already designed; tighten one rule

`Address` (1:N from `Customer`) already answers this: unlimited book entries, `Orders.shipping_address_id` picks one, snapshot preserves it. Remaining delta is a *business rule*, not structure: **exactly one** `is_default = TRUE` per customer. Neither MySQL nor PG enforces "at most one true among many rows" with a plain column check — enforce in the same transaction that sets a new default (clear old, set new) or with a partial unique index in PostgreSQL: `CREATE UNIQUE INDEX ... ON Address(customer_id) WHERE is_default;` (MySQL: generated-column trick.) Naming this shows you think in invariants, not just columns.

### 11.3 "Product variants?" (shoes, size 8/9, colour) — variant owns stock & SKU

```text
Product (1) ───────< N ProductVariant (size/colour)
                     variant_id | product_id | sku (UNIQUE) | price | stock_quantity
OrderItem.product_variant_id → ProductVariant   (was product_id)
```

Key insight to say: **stock (and often price) is per-variant, not per-product.** So `SKU`, price and stock move down to `ProductVariant`; `Product` keeps name/description/category. `OrderItem` points at the variant actually bought; its `unit_price` snapshot logic is unchanged. No variant ever ordered still sits safely in the variant table.

### 11.4 "Soft delete?" — flag, don't erase

```sql
ALTER TABLE Product ADD COLUMN deleted_at TIMESTAMP NULL;  -- NULL = live
```

Rules to state: queries filter `WHERE deleted_at IS NULL`; `ON DELETE RESTRICT` still guards history; and the SKU `UNIQUE` problem — a soft-deleted SKU blocks reuse forever unless you use a partial unique index (PG) or accept it (usually correct for SKUs: identifiers should never be recycled).

### 11.5 "Payments / returns?" (brief, if probed)

- `Payment(order_id FK, amount, status, gateway_ref UNIQUE)` — one order may have several attempts; never store card numbers (PCI + gateway's problem, A4).
- Returns are **new rows**, not edits: `ReturnItem(order_item_id FK, quantity, reason, status)` — history stays append-only, refunds reference the exact billed line.

---

## 12. Mapping to Backend Application Work (REST ↔ Tables)

Design interviews are really asking: *can this person build the API behind the schema?* Close the loop explicitly:

| REST surface (what you build) | Storage (this design) | Note |
|---|---|---|
| `POST /customers` | `INSERT INTO Customer` | `email UNIQUE` → map duplicate-key error to HTTP 409 |
| `GET /products?category_id=...` | `Product JOIN Category` | FK makes the join trivial and indexable |
| `POST /orders` {items:[{product_id, qty}]} | One transaction: `Orders` + n×`OrderItem` + stock decrements | Validation order: stock check → insert → conditional decrement → `COMMIT` |
| `GET /orders/{id}` | `Orders JOIN OrderItem JOIN Product` | Total computed from snapshots, never from live prices |
| `PATCH /orders/{id}/status` | `UPDATE Orders SET status=...` | `CHECK` constraint is the last line of defence behind app validation |

**Transfer to another domain:** The same pattern applies to invoices and line items, or bookings and tickets. A parent record links to many detail rows through a junction table; each row can preserve a price snapshot and its own status lifecycle. The entities change, while the cardinality, key, constraint, and history reasoning stays the same.

> **The 5-minute walkthrough script:** (0:00) assumptions → (0:45) entities & cardinalities, flag the M:N → (1:45) `OrderItem` worked example with two orders → (2:45) keys, FKs, `ON DELETE` table → (3:30) constraints: `DECIMAL`, checks, uniqueness → (4:15) normalisation: name the FDs the flat table breaks → (4:45) snapshots + checkout transaction → invite follow-ups. End on *"what would you like me to extend — variants, discounts, or payments?"* — you choose the next rung.

---

## Interview Q&A

**Q1. Design a database for a simple e-commerce site.**
State assumptions (single seller, INR, registered users, external payments), then entities `Customer, Category, Product, Address, Orders, OrderItem`; cardinalities 1:N everywhere except Orders↔Product M:N resolved by `OrderItem`; keys/FKs with `RESTRICT` on history; constraints (`DECIMAL` money, `CHECK`s, `UNIQUE` email/SKU); and close by noting snapshots preserve billed history. Six tables, six reasoning steps — do not open with DDL.
*Go deeper:* walk the 5-minute script in Section 12; offer variants/discounts as deltas.

**Q2. Why is `OrderItem` a separate table? Why not store products in `Orders`?**
An order has many products and a product appears in many orders — M:N — and a cell can hold only one atomic value, so products cannot live inside an order row. `OrderItem` rows are the pairings, and they naturally carry relationship facts: `quantity` and the `unit_price` charged. Without it you get comma-lists or a mega-table, both of which break integrity and querying.

**Q3. The price of a product changes after purchase. What should the old bill show — and how does your schema guarantee it?**
The old price, always: a bill is history. `Product.price` is current catalogue truth and mutates; `OrderItem.unit_price` is copied at checkout and is a fact about that order line, not a redundant copy of the product. The total is computed from snapshots, so later price changes can never rewrite past orders.

**Q4. Which normal form is your schema in, and how do you know?**
3NF (effectively BCNF here). Each table's key determines all its non-key attributes and nothing else: in a flattened design `customer_id → customer_name/email` and `product_id → product_name/price` would be partial dependencies against the composite `(order_id, product_id)` key (2NF violation), and chains like `order_id → customer_id → customer_email` are transitive (3NF violation). Splitting along those FDs is precisely my six tables.

**Q5. What happens when you delete a product / customer / category?**
It depends on the child: `OrderItem → Product` and `Orders → Customer` are `RESTRICT`, because history cites them — you soft-delete instead. `OrderItem → Orders` and `Address → Customer` are `CASCADE`, because weak children are meaningless alone. `Product → Category` is `SET NULL`, because losing a category label shouldn't lose the product. `ON DELETE` is a per-relationship business decision, not a default.

**Q6. Two users buy the last unit simultaneously. How do you prevent overselling?**
Checkout is one transaction: check stock, insert order + items, and decrement with a conditional update `SET stock = stock − ? WHERE stock >= ?`, committing all-or-nothing. `CHECK (stock >= 0)` is only a safety net; under concurrency the conditional update (or row locks) is what stops both buyers succeeding. Without the transaction you'd get an order with no stock movement, or stock moved with no order.

**Q7. How would you add discounts, variants, or multiple addresses now?**
Additively. Discounts: a `Coupon` table + nullable `coupon_id` on `Orders`, snapshots unchanged. Multiple addresses: already modelled (`Address` 1:N + `shipping_address_id` + snapshot), with a one-default-per-customer invariant. Variants: a `ProductVariant` table owning SKU/price/stock, with `OrderItem` referencing the variant — `Product` keeps only catalogue-level facts. In every case I change the minimum structure and name the invariant that comes with it.

**Q8. Why `DECIMAL` and not `FLOAT` for price? And where do you store the order total?**
`FLOAT/DOUBLE` are binary approximations — `0.1 + 0.2 ≠ 0.3` — so money drifts by paise; `DECIMAL(10,2)` is exact base-10 storage for currency. The total is computed (`SUM(quantity × unit_price)`), not stored as truth, because a stored derived value must be maintained by every writer transactionally or it drifts — if throughput ever forces caching it, it's a cache inside the same transaction, never the source of truth.

---

## Self-check (cover and recall)

- [ ] Can I run the six-step method (requirements → entities → relationships → keys → constraints → normalise) without looking, and state assumptions first?
- [ ] Can I draw the ER diagram from memory, including the M:N Orders↔Product and its resolution?
- [ ] Can I explain `OrderItem` with a concrete 2-product order, row by row, including how the total is derived?
- [ ] Can I justify `unit_price` and address snapshots as correct design, not normalisation violations?
- [ ] Can I name the FDs in the flat mega-table and say which (2NF partial / 3NF transitive) each breaks, plus one insert/update/delete anomaly each?
- [ ] Can I recite the `ON DELETE` decision table with a one-line justification per FK?
- [ ] Can I give the checkout transaction (conditional stock decrement) and explain why `CHECK (stock >= 0)` alone is insufficient?
- [ ] Can I list the status-constraint options (`CHECK` vs `ENUM` vs lookup) across MySQL/PostgreSQL in one breath?
- [ ] Can I sketch deltas for discounts, variants, soft delete, and multiple addresses — each as a minimal additive change?
- [ ] Can I map three REST endpoints to tables and errors (e.g. duplicate email → 409), and transfer the pattern to invoices or bookings?
- [ ] Can I deliver the whole walkthrough in ~5 minutes, ending by inviting a follow-up direction?
