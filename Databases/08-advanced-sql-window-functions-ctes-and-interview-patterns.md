# 08. Advanced SQL & Interview Patterns

> Based on Part 17 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf)
> Basic SQL (joins, `GROUP BY`, subqueries) is covered in LEC-9 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) and the sibling `SQL/` folder — it is not repeated here; this note stays on window functions, CTEs, and interview patterns.

> **Interview TL;DR:** Window functions compute a value *per row* over a related set of rows (`OVER (PARTITION BY ... ORDER BY ...)`) without collapsing rows the way `GROUP BY` does — that one idea powers rankings, running totals, `LAG`/`LEAD`, and top-N-per-group.
> CTEs (`WITH ...`) name intermediate results so a query reads top-down like a program. `EXISTS`/`NOT EXISTS` are the NULL-safe way to test "is there a match?"; `NOT IN` silently breaks when the subquery can return a `NULL`. Most interview SQL questions are one of the solved patterns at the end of this note.

---

## 1. Five-Line Refresher (assuming the basics)

You already need, from `SQL/` (e.g. `03-querying-data-drl.md`): `SELECT ... WHERE`,
`GROUP BY`/`HAVING`, basic joins, and subqueries. This note does **not** re-teach them.
Logical execution order that matters here:

```text
FROM/JOIN -> WHERE -> GROUP BY -> HAVING -> SELECT (incl. window functions)
          -> DISTINCT -> ORDER BY -> LIMIT/OFFSET
```

Two consequences interviewers love: (1) a window function sees rows **after** `WHERE`
filtering, and (2) you **cannot** filter on a window result in the same query's `WHERE`
(`WHERE ROW_NUMBER() ...` is illegal) — wrap it in a CTE/subquery and filter outside.

Our running example (MySQL 8 / PostgreSQL syntax unless noted):

```sql
CREATE TABLE Employee (
    emp_id     INT PRIMARY KEY,
    emp_name   VARCHAR(50),
    dept_id    INT,
    salary     INT,
    manager_id INT          -- NULL for the CEO
);

INSERT INTO Employee VALUES
 ( 1, 'Aarav',  10, 150000, NULL),
 ( 2, 'Priya',  10,  90000,    1),
 ( 3, 'Rahul',  10,  75000,    2),
 ( 4, 'Sneha',  10,  75000,    2),
 ( 5, 'Vikram', 20, 120000,    1),
 ( 6, 'Neha',   20, 110000,    5),
 ( 7, 'Kabir',  20, 110000,    5),
 ( 8, 'Meera',  30,  60000,    1),
 ( 9, 'Tara',   20,  90000,    5),
 (10, 'Dev',    30,  50000,    8);
```

Note the deliberate ties: salaries 110000 (Neha, Kabir) and 75000 (Rahul, Sneha).
Almost every tie trap below uses them.

---

## 2. Window Functions — Intuition First

### 2.1 The problem `GROUP BY` cannot solve

"Show every employee **along with** their department's average salary."

- `GROUP BY dept_id` collapses 10 rows into 3 summary rows — individual employees vanish.
- What you want: keep all 10 rows, but annotate each with a group-level fact.

That annotation is a **window function**: for each row, look at a "window" of related
rows (maybe its whole partition, maybe rows up to it), compute something, attach the
result to that row. Rows are **never collapsed**.

Analogy: a classroom report card. `GROUP BY` = the class-average sheet (one line per class). A window function = every student's marksheet, with the class average and their rank-within-class printed on each student's own sheet.

### 2.2 Anatomy of `OVER (...)`

```sql
RANK() OVER (PARTITION BY dept_id ORDER BY salary DESC) AS rank_in_dept
└──┬──┘ └──────────────────┬──────────────────────────────┘
function              window specification (the OVER clause)
```

| Part | Meaning | If omitted |
|---|---|---|
| `PARTITION BY dept_id` | Restart the calculation separately for each department (like `GROUP BY`, but rows stay). | Whole result set is one partition. |
| `ORDER BY salary DESC` | Order rows *inside* each partition — defines ranking order, `LAG`/`LEAD` neighbours, and running-total direction. | Order is unspecified/arbitrary — dangerous for `LAG`, running totals, `ROW_NUMBER`. |
| *(no `ORDER BY`)* | e.g. `SUM(salary) OVER (PARTITION BY dept_id)` gives the department total repeated on every row of that department. | — |

```sql
SELECT emp_name, dept_id, salary,
       SUM(salary) OVER (PARTITION BY dept_id) AS dept_total,
       AVG(salary) OVER (PARTITION BY dept_id) AS dept_avg
FROM Employee
ORDER BY dept_id, salary DESC;
```

| emp_name | dept_id | salary | dept_total | dept_avg |
|---|---:|---:|---:|---:|
| Aarav | 10 | 150000 | 390000 | 97500 |
| Priya | 10 | 90000 | 390000 | 97500 |
| Rahul | 10 | 75000 | 390000 | 97500 |
| Sneha | 10 | 75000 | 390000 | 97500 |
| Vikram | 20 | 120000 | 430000 | 107500 |
| Neha | 20 | 110000 | 430000 | 107500 |
| Kabir | 20 | 110000 | 430000 | 107500 |
| Tara | 20 | 90000 | 430000 | 107500 |
| Meera | 30 | 60000 | 110000 | 55000 |
| Dev | 30 | 50000 | 110000 | 55000 |

Ten rows in, ten rows out — grouped information without losing detail. That is the
entire trick; everything below is choosing the right function and window.

---

## 3. `ROW_NUMBER` vs `RANK` vs `DENSE_RANK` (the #1 tie question)

```sql
SELECT emp_name, dept_id, salary,
       ROW_NUMBER() OVER (PARTITION BY dept_id ORDER BY salary DESC) AS rn,
       RANK()       OVER (PARTITION BY dept_id ORDER BY salary DESC) AS rnk,
       DENSE_RANK() OVER (PARTITION BY dept_id ORDER BY salary DESC) AS drnk
FROM Employee
ORDER BY dept_id, salary DESC;
```

Output (dept 20 is the teaching case — read it row by row):

| emp_name | dept_id | salary | rn | rnk | drnk |
|---|---:|---:|---:|---:|---:|
| Vikram | 20 | 120000 | 1 | **1** | **1** |
| Neha | 20 | 110000 | 2 | **2** | **2** |
| Kabir | 20 | 110000 | 3 | **2** | **2** |
| Tara | 20 | 90000 | 4 | **4** | **3** |

Step through it: Neha and Kabir tie at 110000.

- `ROW_NUMBER()` must give distinct numbers, so it arbitrarily orders the tie:
  Neha 2, Kabir 3. Which one gets 2 is **not guaranteed** (no tie-breaker in `ORDER BY`).
- `RANK()` gives both the tie rank 2, then **skips** 3 (Tara is 4) — because Tara is
  the 4th row. Rank = 1 + (number of rows strictly before you).
- `DENSE_RANK()` gives both 2, then Tara **3** — no gaps; it counts distinct values before you.

| Function | Ties share value? | Gaps after tie? | Use it for |
|---|---|---|---|
| `ROW_NUMBER()` | No — forced unique, arbitrary among ties | No | "Pick exactly one row per group" (top-1 per dept) |
| `RANK()` | Yes | **Yes** (1, 2, 2, 4) | Leaderboards where position must reflect how many people are ahead |
| `DENSE_RANK()` | Yes | No (1, 2, 2, 3) | "Nth highest *distinct* salary", podium places |

> ⚠️ **Common interview trap:** "Second-highest salary" almost always means the
> second-highest **distinct** value → `DENSE_RANK() = 2`. `RANK() = 2` fails when the
> top salary is tied (ranks become 1, 1, 3 — nothing has rank 2). `ROW_NUMBER() = 2`
> returns the second *row*, which may equal the top salary. Full solution in §10.1.

Add a deterministic tie-breaker when you use `ROW_NUMBER()` for picking a row:
`ORDER BY salary DESC, emp_id ASC` — otherwise the "winner" among ties can change
between runs or plans, which is a real production bug, not pedantry.

Bonus: `NTILE(4) OVER (ORDER BY salary DESC)` splits rows into 4 roughly equal
buckets (quartiles) — handy for "top quartile of spenders". Bucket sizes differ by
at most one row; the extra rows go to earlier buckets.

---

## 4. Aggregate Window Functions: Running Totals and the Frame Clause

```sql
CREATE TABLE Sale (sale_date DATE, amount INT);
INSERT INTO Sale VALUES
 ('2026-01-05', 1000), ('2026-01-05', 500), ('2026-01-12', 2000),
 ('2026-01-19', 1500), ('2026-01-26', 3000);
```

```sql
SELECT sale_date, amount,
       SUM(amount) OVER (ORDER BY sale_date
                         ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW) AS running_total
FROM Sale;
```

| sale_date | amount | running_total |
|---|---:|---:|
| 2026-01-05 | 1000 | 1000 |
| 2026-01-05 | 500 | 1500 |
| 2026-01-12 | 2000 | 3500 |
| 2026-01-19 | 1500 | 5000 |
| 2026-01-26 | 3000 | 8000 |

The **frame clause** (`ROWS BETWEEN ... AND ...`) says exactly which rows feed the
aggregate for the current row:

- `ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW` — cumulative from the start.
- `ROWS BETWEEN 2 PRECEDING AND CURRENT ROW` — rolling window of the last 3 rows
  (e.g. 3-day moving average of daily sales).
- `ROWS BETWEEN CURRENT ROW AND UNBOUNDED FOLLOWING` — "remaining total from here on".

> ⚠️ **Trap — the default frame:** with `ORDER BY` present and no frame clause, the
> SQL-standard default is `RANGE BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW`, and
> `RANGE` includes **peer rows** (rows tied on `ORDER BY`) in full. So without the
> explicit `ROWS` frame above, both 2026-01-05 rows would show `1500` (each sees
> "all rows up to my date", peers included). Interviewers probe exactly this:
> "why did both Jan-05 rows show the same running total?" — fix it by writing the
> frame explicitly, which is good practice anyway. `ROWS` counts physical rows;
> `RANGE` works on value distance (used with offsets like `RANGE BETWEEN 7 PRECEDING...`
> on numeric/date ordering columns).

---

## 5. `LAG` / `LEAD`: Comparing a Row to its Neighbour

`LAG(col)` = value from the previous row in the window order; `LEAD(col)` = next row.
`LAG(col, n, default)` looks `n` rows back, returning `default` (NULL if omitted)
when there is no such row. Classic use: month-over-month change.

```sql
CREATE TABLE MonthlySales (sales_month DATE, revenue INT);
INSERT INTO MonthlySales VALUES
 ('2026-01-01', 10000), ('2026-02-01', 12000),
 ('2026-03-01', 11000), ('2026-04-01', 15000);

SELECT sales_month, revenue,
       LAG(revenue) OVER (ORDER BY sales_month) AS prev_month,
       revenue - LAG(revenue) OVER (ORDER BY sales_month) AS mom_change
FROM MonthlySales
ORDER BY sales_month;
```

| sales_month | revenue | prev_month | mom_change |
|---|---:|---:|---:|
| 2026-01-01 | 10000 | NULL | NULL |
| 2026-02-01 | 12000 | 10000 | 2000 |
| 2026-03-01 | 11000 | 12000 | −1000 |
| 2026-04-01 | 15000 | 11000 | 4000 |

Stepped through: for Feb, `LAG` reaches one row back in month order → Jan's 10000;
1000-rows-back arithmetic gives +2000. January has no predecessor → `NULL`, and
`10000 − NULL = NULL` (three-valued logic — NULL poisons arithmetic, correctly).

> **First-row surprise:** students expect `prev_month = 0` for January. It's `NULL`
> unless you pass a default: `LAG(revenue, 1, 0)`. Mentioning this unprompted is a
> free "I have actually written this" signal. Same pattern detects churn
> (previous balance NULL or 0 → new user), price drops, and gaps in time series.

---

## 6. Window Functions vs `GROUP BY` — the Honest Comparison

| Aspect | `GROUP BY` | Window function |
|---|---|---|
| Output rows | One per group (collapsed) | One per input row (preserved) |
| Can show detail columns? | No — non-aggregated columns must be in `GROUP BY` | Yes — every original column stays |
| Typical question | "Total salary per department" | "Each employee vs their department average" |
| Filter on the result | `HAVING` (on groups) | Needs outer query: wrap in CTE, filter in outer `WHERE` |
| Use together? | Window runs *after* grouping (on grouped rows) | e.g. rank departments by their total headcount |

Rule of thumb to say out loud: **"`GROUP BY` answers a question about the group; a window function answers a question about each row *in context of* its group."** If the interviewer asks for names *and* an aggregate, that sentence picks the tool.

---

## 7. CTEs: Making Queries Read Like Programs

A **CTE (Common Table Expression)** named with `WITH` is a named, reusable
intermediate result. It replaces deeply nested subqueries:

```sql
-- Nested (hard to read, hard to debug step-by-step):
SELECT e.emp_name, e.salary
FROM Employee e
WHERE e.salary > (SELECT AVG(salary) FROM Employee WHERE dept_id = e.dept_id);

-- CTE version: name the step, then use it.
WITH DeptAvg AS (
    SELECT dept_id, AVG(salary) AS avg_salary
    FROM Employee
    GROUP BY dept_id
)
SELECT e.emp_name, e.salary, d.avg_salary
FROM Employee e
JOIN DeptAvg d ON d.dept_id = e.dept_id
WHERE e.salary > d.avg_salary;
```

Benefits to name in an interview: readability (top-down, each step named),
debuggability (run the CTE alone to inspect it), and reuse (reference it multiple
times in one statement — MySQL 8 and PostgreSQL support multiple CTEs and, in
PG 12+, may *inline* a CTE like a view; MySQL 8.0.1+ added `WITH`).

> ⚠️ **Trap:** a CTE is **not** a persistent table and not automatically faster.
> It's a query-scoping device. In older PostgreSQL it acted as an optimisation
> fence (materialised); modern engines usually inline single-use CTEs. Don't claim
> "CTEs are faster than subqueries" — claim "CTEs are clearer; performance depends
> on whether the optimiser inlines or materialises, which I check with `EXPLAIN`."

### 7.1 Recursive CTEs: Walking a Hierarchy (Org Chart)

Problem: employees have `manager_id`. "List everyone under Aarav, with their depth"
cannot be done with a fixed number of joins — depth is unknown. A **recursive CTE**
applies the same step repeatedly until no new rows appear. Two mandatory parts:

1. **Anchor member** — the starting rows (the CEO, level 0).
2. **Recursive member** — joins the working table back to `Employee` to get their
   direct reports (level + 1). Connected with `UNION ALL`.

```sql
WITH RECURSIVE OrgChart AS (
    -- Anchor: CEO
    SELECT emp_id, emp_name, manager_id, 0 AS level
    FROM Employee
    WHERE manager_id IS NULL

    UNION ALL

    -- Recursive: direct reports of everyone found so far
    SELECT e.emp_id, e.emp_name, e.manager_id, o.level + 1
    FROM Employee e
    JOIN OrgChart o ON e.manager_id = o.emp_id
)
SELECT emp_id, emp_name, level FROM OrgChart ORDER BY level, emp_id;
```

Trace it iteration by iteration (this is what an interviewer wants to hear):

| Iteration | Rows added | Why |
|---|---|---|
| Anchor | Aarav (level 0) | `manager_id IS NULL` |
| 1 | Priya, Vikram, Meera (level 1) | Their `manager_id = 1` (Aarav) |
| 2 | Rahul, Sneha, Neha, Kabir, Tara, Dev (level 2) | Reports of levels-1 managers |
| 3 | — none — | Nobody reports to level-2 employees; recursion stops |

Final output is all 10 employees with levels 0–2. Each iteration is exactly one
self-join; the engine repeats it until the recursive member yields zero rows.

**Cycle guard (the follow-up question that separates candidates):** if bad data
created a management cycle (A manages B manages A), naive recursion never
terminates. Defences: (a) cap depth — `WHERE o.level < 100` in the recursive member;
(b) track a path string (PostgreSQL: `path || '/' || emp_id`, and stop if the id is
already in the path); (c) realistically, validate acyclicity with a `CHECK`/trigger
or app-level invariant, because the recursion is usually a symptom. Saying "I'd cap
the level and alert on hitting the cap" is a strong interview answer.

Dialect note: PostgreSQL and MySQL 8 both support `WITH RECURSIVE`; SQL Server uses
`WITH` without the `RECURSIVE` keyword. MySQL requires `UNION ALL` (plain `UNION`
in the recursive member is restricted) — another reason `UNION ALL` is the default
choice in recursion (and faster: no dedup sort).

---

## 8. `EXISTS` vs `IN` vs `JOIN` + `DISTINCT` — and the `NOT IN` NULL Trap

Three ways to ask "employees who have at least one order":

```sql
-- (a) EXISTS: semi-join semantics — "true if ANY match exists"
SELECT emp_name FROM Employee e
WHERE EXISTS (SELECT 1 FROM Orders o WHERE o.emp_id = e.emp_id);

-- (b) IN: membership in a list produced by the subquery
SELECT emp_name FROM Employee
WHERE emp_id IN (SELECT emp_id FROM Orders);

-- (c) JOIN + DISTINCT: emulate a semi-join, then dedupe
SELECT DISTINCT e.emp_name
FROM Employee e
JOIN Orders o ON o.emp_id = e.emp_id;
```

| | `EXISTS` | `IN` | `JOIN` + `DISTINCT` |
|---|---|---|---|
| Rows returned | Outer rows, once each | Outer rows, once each | After `DISTINCT`, once each (but the join itself can multiply rows first) |
| Stops early? | Yes — stops at first match per outer row; never builds a list | Engine may materialise/dedupe the list (plan-dependent) | No — processes all matches, then dedupes |
| NULL in subquery result | Unaffected (only true/false on match existence) | Where-list `NULL` just never matches an `=` | N/A |
| Readability | Best for correlated checks | Fine for small literal lists | Familiar but easy to forget `DISTINCT` |

Do **not** claim "`EXISTS` is always faster" as a law — modern optimisers often
rewrite `IN` to a semi-join. The defensible claim: "`EXISTS` has the cleanest
semantics for existence checks, short-circuits conceptually, and — unlike `NOT IN` —
is NULL-safe. I'd verify with `EXPLAIN` on real data."

### The classic bug: `NOT IN` + `NULL` returns nothing

```sql
-- Orders.emp_id is nullable; suppose one order has emp_id = NULL.
SELECT emp_name FROM Employee
WHERE emp_id NOT IN (SELECT emp_id FROM Orders);   -- BUG: returns ZERO rows
```

Why: for an employee with no orders, say `emp_id = 9`, the engine tests
`9 = 5 (FALSE)`, `9 = 7 (FALSE)`, `9 = NULL (UNKNOWN)`. `NOT IN` needs *every*
comparison FALSE; one UNKNOWN makes the whole result UNKNOWN, and `WHERE` drops
UNKNOWN. Every employee hits the `NULL` row → **empty result**, silently wrong.

The fix — always `NOT EXISTS` for anti-joins:

```sql
SELECT emp_name FROM Employee e
WHERE NOT EXISTS (SELECT 1 FROM Orders o WHERE o.emp_id = e.emp_id);
-- also safe: NOT IN (SELECT emp_id FROM Orders WHERE emp_id IS NOT NULL)
```

> ⚠️ **Interview trap, verbatim form:** "What's wrong with this query?" followed by
> `NOT IN` over a nullable column. This single bug has probably failed more
> candidates than any other SQL question — the source PDF states only "`EXISTS`
> more efficient for large subqueries", which misses the correctness point entirely.

---

## 9. `CASE` and `UNION` vs `UNION ALL`

### 9.1 `CASE` — conditional logic inside `SELECT`

```sql
SELECT emp_name, salary,
       CASE WHEN salary >= 100000 THEN 'Senior'
            WHEN salary >=  75000 THEN 'Mid'
            ELSE 'Junior'
       END AS grade
FROM Employee;
```

Two forms: **searched** `CASE WHEN condition ...` (conditions evaluated top-to-bottom,
first TRUE wins; supports `>`, `BETWEEN`, anything) and **simple**
`CASE salary WHEN 100000 THEN ...` (equality only). Default to searched form.
Note evaluation order matters: check the highest band first, as above, because
`salary >= 75000` would also swallow the seniors if tested first.

### 9.2 `UNION` vs `UNION ALL`

```sql
SELECT emp_name FROM Employee WHERE dept_id = 10
UNION
SELECT emp_name FROM Employee WHERE dept_id = 20;
```

| | `UNION` | `UNION ALL` |
|---|---|---|
| Duplicates | Removed (sort/hash dedupe) | Kept, exactly as produced |
| Cost | Extra dedupe step | Cheaper/faster |
| Column rules | Same number of columns, compatible types; names from first branch | Same rules |
| Ordering | No guaranteed order without `ORDER BY` on the whole compound | Branches may interleave; `ORDER BY` at the very end orders everything |

Use `UNION ALL` unless you *need* deduplication (merging overlapping sets,
recursive CTEs). Interviewers ask this expecting "UNION removes duplicates, UNION ALL
is faster — so default to ALL and dedupe deliberately." Add: `INTERSECT` / `EXCEPT`
(standard SQL; SQL Server uses `INTERSECT`/`EXCEPT`, MySQL 8.0.31+ added both) for
"in both" / "in first but not second".

---

## 10. The Canonical Patterns (each solved, with output)

### 10.1 Second-Highest Salary — three methods, and what "second" means

Define terms first (say this out loud): **second-highest *distinct* salary**.
With our data, distinct salaries descending: 150000, 120000, 110000, 90000, 75000,
60000, 50000 → answer **120000**, even though Vikram is also the 2nd *row*.

Method 1 — `MAX` below the max (simple, portable):

```sql
SELECT MAX(salary) AS second_highest
FROM Employee
WHERE salary < (SELECT MAX(salary) FROM Employee);
-- 120000
```

Method 2 — `DENSE_RANK` (handles ties by definition):

```sql
WITH Ranked AS (
    SELECT salary,
           DENSE_RANK() OVER (ORDER BY salary DESC) AS drnk
    FROM Employee
)
SELECT DISTINCT salary FROM Ranked WHERE drnk = 2;
-- 120000
```

Method 3 — `LIMIT 1 OFFSET 1` (works in MySQL/PostgreSQL):

```sql
SELECT DISTINCT salary FROM Employee
ORDER BY salary DESC
LIMIT 1 OFFSET 1;
-- 120000   (dialect: SQL Server/Oracle use OFFSET ... FETCH NEXT 1 ROW ONLY)
```

| Method | Tie behaviour | Edge case |
|---|---|---|
| `MAX < (MAX)` | Correct for distinct-second | Empty table or single distinct salary → `NULL` (one row, value NULL) |
| `DENSE_RANK = 2` | Correct for distinct-second; generalises to Nth (`drnk = N`) | No 2nd distinct value → zero rows (not NULL row) |
| `LIMIT/OFFSET` | Correct **only with `DISTINCT`** | Without `DISTINCT`, tied top salary (e.g. two people at 150000) makes offset-1 land on 150000 again |

Follow-up the interviewer will ask: "What if two employees share the top salary?"
Answer: distinct-second is unchanged (120000); `RANK()`-based attempts break
(1, 1, 3 — no rank 2); plain `LIMIT/OFFSET` without `DISTINCT` breaks. That one
sentence shows you understand *why* `DENSE_RANK` is the robust answer, not just
that it works today.

### 10.2 Top-N-Per-Group (top earner(s) per department)

```sql
WITH Ranked AS (
    SELECT emp_name, dept_id, salary,
           DENSE_RANK() OVER (PARTITION BY dept_id ORDER BY salary DESC) AS rnk
    FROM Employee
)
SELECT emp_name, dept_id, salary FROM Ranked WHERE rnk <= 2;
```

| emp_name | dept_id | salary |
|---|---:|---:|
| Aarav | 10 | 150000 |
| Priya | 10 | 90000 |
| Vikram | 20 | 120000 |
| Neha | 20 | 110000 |
| Kabir | 20 | 110000 |
| Meera | 30 | 60000 |
| Dev | 30 | 50000 |

Dept 30 returns both rows: `rnk <= 2` on a 2-person department returns everyone —
correct if "top 2 distinct salary levels" is intended; with `ROW_NUMBER() <= 2`
it also returns both (only 2 rows). The real choice: `DENSE_RANK` returns **ties
included** (Neha *and* Kabir above), `ROW_NUMBER` returns exactly N rows per group
and arbitrarily drops one tied person. State which semantics you picked and why —
that choice *is* the interview answer.

For "top 2 earners per department, exact rows" use
`ROW_NUMBER() OVER (PARTITION BY dept_id ORDER BY salary DESC, emp_name) <= 2`.
Without a tie-breaker, which tied employee survives is nondeterministic.

### 10.3 Employees Earning More Than Their Manager (self-join)

A table joined to itself under two aliases: one alias plays "employee", the
other plays "manager". This is the single most asked join question.

```sql
SELECT e.emp_name  AS employee,
       e.salary    AS emp_salary,
       m.emp_name  AS manager,
       m.salary    AS mgr_salary
FROM Employee e
JOIN Employee m ON e.manager_id = m.emp_id
WHERE e.salary > m.salary;
```

Step through: the `JOIN` produces (employee, manager) pairs —
Priya/Aarav (90000 vs 150000, no), Rahul/Priya (75000 vs 90000, no),
Neha/Vikram (110000 vs 120000, no), … — **no employee qualifies** with our data,
which is itself worth saying ("empty result is a valid result"). Add a row to see
it fire: insert `(11, 'Ira', 20, 130000, 5)` → Ira (130000) > Vikram (120000) →
one row: `Ira | 130000 | Vikram | 120000`. Note Aarav (manager NULL) can never
join (`NULL = anything` is UNKNOWN) — correct behaviour, not a bug; use `LEFT JOIN`
only if you want the CEO listed with a NULL manager.

The correlated-subquery alternative
(`WHERE salary > (SELECT salary FROM Employee WHERE emp_id = e.manager_id)`)
does the same job — mention both; self-join is the idiomatic answer.

### 10.4 Department-Wise Max Salary — *Names*, and the Tie Trap

Trap version (returns a number, or silently loses names):

```sql
SELECT dept_id, MAX(salary) FROM Employee GROUP BY dept_id;
-- 10 | 150000      20 | 120000      30 | 60000   <- names are gone
```

Correct version A — `MAX` + join back (returns **all** tied top earners):

```sql
WITH DeptMax AS (
    SELECT dept_id, MAX(salary) AS max_salary
    FROM Employee GROUP BY dept_id
)
SELECT e.emp_name, e.dept_id, e.salary
FROM Employee e
JOIN DeptMax d ON d.dept_id = e.dept_id AND e.salary = d.max_salary;
-- Aarav 10 150000 | Vikram 20 120000 | Meera 30 60000
```

Correct version B — window `RANK() = 1` (same result, one pass; `DENSE_RANK() = 1` is equivalent here since rank 1 has no gaps above it):

```sql
WITH Ranked AS (
    SELECT emp_name, dept_id, salary,
           RANK() OVER (PARTITION BY dept_id ORDER BY salary DESC) AS rnk
    FROM Employee
)
SELECT emp_name, dept_id, salary FROM Ranked WHERE rnk = 1;
```

> ⚠️ **The trap both versions avoid — and `ROW_NUMBER` falls into:** if Neha and
> Kabir both earned 120000, versions A and B return **both** names. `ROW_NUMBER() = 1`
> returns exactly one of them — arbitrarily. Interviewers phrase it as: "Now two
> people tie for max in a department. Does your query return both?" If you picked
> `ROW_NUMBER`, you must say "it returns one, and if the requirement is all top
> earners, that's wrong — `RANK`/`DENSE_RANK` or the join-back is right."
> Volunteering the ambiguity scores more than the SQL does.

### 10.5 Duplicate Rows (find them, then remove them)

```sql
-- Find: groups of identical (email) with count > 1
SELECT email, COUNT(*) AS cnt
FROM Customer
GROUP BY email
HAVING COUNT(*) > 1;

-- Remove exact-duplicate rows, keeping the lowest id (portable pattern):
DELETE c1 FROM Customer c1
JOIN Customer c2
  ON c1.email = c2.email AND c1.customer_id > c2.customer_id;   -- MySQL
```

PostgreSQL has no multi-table `DELETE`; the portable equivalent keeps `MIN(customer_id)` per email in a `NOT IN`/`USING` clause. The pattern to state: "identify with `GROUP BY`/`HAVING`, delete all but one survivor chosen by a stable key (`MIN(id)`), and do it inside a transaction." Mentioning the transaction is the production-grade touch.

### 10.6 Gaps-and-Islands Lite: Consecutive Days

Problem: "Find users active on 3+ consecutive days" — the classic hard version.
Digestible core trick: within a user's dates sorted ascending, assign
`ROW_NUMBER()`; then `activity_date − row_number` is **constant within a streak**
(each extra day increments both date and row number by 1). Group by that.

```sql
CREATE TABLE Activity (user_id INT, activity_date DATE);
INSERT INTO Activity VALUES
 (7,'2026-01-01'),(7,'2026-01-02'),(7,'2026-01-03'),
 (7,'2026-01-05'),(7,'2026-01-06'),(7,'2026-01-10');

WITH Numbered AS (
    SELECT user_id, activity_date,
           ROW_NUMBER() OVER (PARTITION BY user_id ORDER BY activity_date) AS rn
    FROM Activity
),
Islands AS (
    SELECT user_id, activity_date,
           DATE_SUB(activity_date, INTERVAL rn DAY) AS island_key  -- MySQL; PG: activity_date - rn
    FROM Numbered
)
SELECT user_id, island_key,
       COUNT(*) AS streak_days,
       MIN(activity_date) AS streak_start, MAX(activity_date) AS streak_end
FROM Islands
GROUP BY user_id, island_key
HAVING COUNT(*) >= 3;
```

Trace for user 7: dates 01,02,03 get rn 1,2,3 → `date − rn day` = Dec-31'ish key
for all three (same island); 05 (rn 4) → key Jan-01; 06 (rn 5) → key Jan-01 —
same island as 05; 10 (rn 6) → key Jan-04, alone. Groups: streaks of 3, 2, 1 →
`HAVING >= 3` keeps only Jan 01–03. You'd present the *idea* ("date minus
row-number is constant across a streak") and the trace; nobody expects flawless
dialect syntax under pressure. (Simpler variant: `LAG` to flag "previous day was
yesterday", then group consecutive true flags — same family.)

---

## 11. Dialect Notes: `LIMIT`/`OFFSET` vs `TOP`/`FETCH`

| Dialect | "Top 5 rows" | Notes |
|---|---|---|
| MySQL, PostgreSQL, SQLite | `LIMIT 5` / `LIMIT 5 OFFSET 10` | `LIMIT count OFFSET start`; also `OFFSET start ROWS FETCH NEXT n ROWS ONLY` (standard SQL, PG supports) |
| SQL Server | `SELECT TOP 5 ...` | Or standard `ORDER BY ... OFFSET 10 ROWS FETCH NEXT 5 ROWS ONLY` (requires `ORDER BY`) |
| Oracle 12c+ | `FETCH FIRST 5 ROWS ONLY` | `TOP` does not exist |

Two interview-grade points: (1) `LIMIT` **without `ORDER BY` is nondeterministic** — "first 5" of an unordered set means nothing stable; always pair them. (2) Deep `OFFSET` pagination (`OFFSET 1000000`) forces the engine to step through and discard a million rows; production systems use keyset/cursor pagination — `WHERE id > :last_seen_id ORDER BY id LIMIT 50` — which jumps straight to the resume point via the index. In any high-volume system — a large order-history table, a message/activity feed, a busy e-commerce catalogue — paging through a big table is exactly where this follow-up lands well.

---

## 12. The Mistakes Students Actually Make (say these out loud, then avoid them)

1. **Filtering a window function in `WHERE`** — illegal; wrap in a CTE/subquery.  2. **`ROW_NUMBER` where ties matter** — silently drops or invents a winner.
3. **`NOT IN` over a nullable column** — returns zero rows, looks like "no data".  4. **`LIMIT` without `ORDER BY`** — nondeterministic "top N".
5. **Forgetting the frame clause** — peer rows (`RANGE` default) double-count running totals on tied dates.
6. **`LAG` first-row panic** — `NULL` is correct; supply a default explicitly.
7. **Joining back on `MAX(salary)` without the department condition** — matches every employee at that salary in *every* department.
8. **Recursive CTE without a termination/cycle guard** — infinite loop on bad data.  9. **`UNION` by default** — pays for dedupe you didn't need; `UNION ALL` is the default, dedupe deliberately.
10. **Assuming the source's ranking snippet is robust** — the crash-course PDF's `LIMIT 1 OFFSET 1` second-highest query needs `DISTINCT` (see §10.1).

---

## Interview Q&A

**Q1. Difference between `ROW_NUMBER()`, `RANK()` and `DENSE_RANK()`?**
All three rank rows within a partition ordered by your clause. `ROW_NUMBER` forces
unique 1,2,3,4 even across ties (arbitrary order among tied rows). `RANK` shares the
rank across ties then skips (1,2,2,4) — rank equals position. `DENSE_RANK` shares
across ties with no skip (1,2,2,3) — it counts distinct values before you, which is
why "second-highest distinct salary" is `DENSE_RANK = 2`.
*Go deeper: `NTILE(n)` for quartile buckets; add a tie-breaker column when the pick must be deterministic.*

**Q2. Window function vs `GROUP BY`?**
`GROUP BY` collapses rows into one summary row per group — you get group facts but
lose the detail rows. A window function keeps every row and annotates each with a
value computed over its partition/window, e.g. each employee with their department
average. Window functions run after `GROUP BY`/`HAVING` in logical order, and you
filter on them from an outer query, not in `WHERE`.

**Q3. Write a query for the second-highest salary.**
Using `DENSE_RANK`: rank all rows by salary descending, take `drnk = 2`, `DISTINCT`
the salary — 120000 in my example. The simple alternative is
`SELECT MAX(salary) WHERE salary < (SELECT MAX(salary))`. Both mean second-highest
*distinct* value, so tied top salaries don't break them, unlike `RANK` (1,1,3 — no
rank 2) or `LIMIT/OFFSET` without `DISTINCT`.

**Q4. `EXISTS` vs `IN` vs `JOIN`?**
`EXISTS` tests whether any matching row exists per outer row — semi-join semantics,
returns each outer row once, conceptually stops at the first match. `IN` tests
membership in the subquery's value list and is fine for existence too. A plain
`JOIN` multiplies rows, so you must add `DISTINCT` to imitate a semi-join. The
decisive difference is negation: `NOT EXISTS` is NULL-safe, `NOT IN` returns zero
rows if the subquery contains a single `NULL`.

**Q5. Why does my `NOT IN` query return no rows?**
Three-valued logic. `x NOT IN (1, 2, NULL)` is UNKNOWN for every `x` because the
comparison against `NULL` is UNKNOWN, and `NOT (FALSE OR UNKNOWN)` stays UNKNOWN —
`WHERE` drops UNKNOWN. Fix with `NOT EXISTS`, or filter `WHERE col IS NOT NULL`
inside the subquery. Same root cause as `WHERE col = NULL` never matching.

**Q6. What is a recursive CTE and where would you use it?**
`WITH RECURSIVE` combines an anchor member (starting rows, e.g. the CEO at level 0)
with a recursive member that repeatedly joins the working result back to the table
(direct reports, level + 1) via `UNION ALL`, until no new rows appear. Use it for
hierarchies of unbounded depth — org charts, category trees, BOMs. Guard against
data cycles with a depth cap or path tracking so bad data can't loop forever.

**Q7. Top earner per department — and what if two employees tie?**
`RANK()` (or `DENSE_RANK()`) partitioned by department ordered by salary descending,
filter rank = 1 in an outer query — ties both appear, which is usually the correct
semantics for "top earners". `ROW_NUMBER() = 1` returns exactly one row per
department but picks the tied winner arbitrarily; I'd only use it if the requirement
is literally one row, and then with a tie-breaker like `emp_id` for determinism.

**Q8. `UNION` vs `UNION ALL`?**
`UNION ALL` concatenates both result sets as-is — faster, no dedupe. `UNION`
additionally removes duplicate rows (sort/hash), costing extra work. Default to
`UNION ALL` (and in recursive CTEs it's required in MySQL); reach for `UNION` only
when overlapping branches might produce the same row twice. Both need matching
column counts/types; ordering of the combined result needs an `ORDER BY` at the end.

---

## Self-check (cover and recall)

- [ ] I can state the window-function sentence: "same row count, annotated per row" and contrast it with `GROUP BY` collapsing rows.
- [ ] Given salaries 120, 110, 110, 90 I can write the `ROW_NUMBER` / `RANK` / `DENSE_RANK` columns (1,2,3,4 / 1,2,2,4 / 1,2,2,3) without notes.
- [ ] I can explain why `DENSE_RANK = 2` is "second-highest *distinct* salary" and why `RANK = 2` breaks on a tied top salary.
- [ ] I can write a running total with an explicit `ROWS BETWEEN UNBOUNDED PRECEDING AND CURRENT ROW` frame and explain the peer-row default-frame trap.
- [ ] I can build month-over-month change with `LAG`, and say why the first month is `NULL` (and how to default it).
- [ ] I can sketch a recursive CTE (anchor + recursive member, `UNION ALL`) and trace the org chart level by level; I know the cycle-guard answer.
- [ ] I can explain the `NOT IN` + `NULL` bug in one breath and rewrite it as `NOT EXISTS`.
- [ ] I can write "employees earning more than their manager" as a self-join with two aliases, and predict the (possibly empty) result.
- [ ] I can get top-earner *names* per department two ways (join back on `MAX`, or `RANK = 1`) and say which ties each preserves.
- [ ] I know `LIMIT/OFFSET` (MySQL/PG) vs `TOP`/`FETCH` (SQL Server/Oracle), why `LIMIT` needs `ORDER BY`, and the keyset-pagination alternative for page 100000.
- [ ] I can give the gaps-and-islands key idea: "`date − ROW_NUMBER` is constant within a streak."
