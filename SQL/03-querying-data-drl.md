# 03. Querying Data (`DRL / DQL`)

> Based on the **Data Retrieval Language (DRL)** section of [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf).

---

## 1. Basic `SELECT` & Logical Execution Order

```sql
SELECT col1, col2
FROM table_name;
```

### Written Order vs. Logical Execution Order

Even though you **write** `SELECT` first and `FROM` second (the lecture notes summarize this as executing "from right to left"), the SQL engine evaluates clauses in a specific **logical order**:

```text
1. FROM       ──► Pick the source table(s) (and apply JOINs)
2. WHERE      ──► Filter individual rows
3. GROUP BY   ──► Bucket surviving rows into groups
4. HAVING     ──► Filter those groups (usually on aggregates)
5. SELECT     ──► Compute expressions & pick output columns
6. DISTINCT   ──► Remove duplicate output rows
7. ORDER BY   ──► Sort the final result set
8. LIMIT      ──► Restrict how many rows are returned
```

> **Why this matters:** Because `WHERE` runs **before** `SELECT`, you cannot reference a `SELECT` column alias (like `SELECT price * 1.1 AS total ... WHERE total > 100`) inside `WHERE` in standard SQL—you can only use `SELECT` aliases in `ORDER BY` (and `GROUP BY`/`HAVING` in some dialects like MySQL, though PostgreSQL forbids it in `GROUP BY`).

---

## 2. `SELECT` Without `FROM` (`DUAL` Table)

You can evaluate expressions or built-in functions without querying a real table:

```sql
SELECT 55 + 11;           -- 66
SELECT NOW();             -- current date and time (MySQL)
SELECT UCASE('hello');    -- 'HELLO' (MySQL; UPPER('hello') in standard SQL/PostgreSQL/SQLite)
```

Behind the scenes, engines like Oracle (and MySQL, optionally via `FROM DUAL`) treat this as selecting from a built-in 1-row dummy table called `DUAL`.

---

## 3. Filtering Rows with `WHERE`

`WHERE` keeps only rows where the condition evaluates to `TRUE` (rows evaluating to `FALSE` or `UNKNOWN` are dropped).

### A. Comparison & Logical Operators (`AND`, `OR`, `NOT`)

```sql
SELECT * FROM customer WHERE age > 18;
SELECT * FROM customer WHERE country = 'India' AND age >= 18;
SELECT * FROM customer WHERE country = 'India' OR country = 'USA';
SELECT * FROM customer WHERE col_name NOT IN (1, 2, 3, 4);
```

> **Precedence rule:** `AND` binds tighter than `OR` (just like `*` before `+`). Always use parentheses when mixing them:
> ```sql
> WHERE (country = 'India' OR country = 'USA') AND age >= 18
> ```

---

### B. `BETWEEN` (Inclusive Range)

```sql
SELECT * FROM customer WHERE age BETWEEN 18 AND 60;
```
- **Both endpoints are inclusive** (`age >= 18 AND age <= 60`).
- Works for numbers, dates (`'2025-01-01' AND '2025-12-31'`), and strings.

---

### C. `IN` (Shorthand for Multiple `OR`s)

```sql
SELECT *
FROM officers
WHERE officer_name IN ('Lakshay', 'Maharana Pratap', 'Deepika');
```
- Cleaner and easier to read than `officer_name = 'Lakshay' OR officer_name = ...`.
- Watch out for `NOT IN` when the list contains `NULL`: `x NOT IN (1, NULL)` evaluates to `UNKNOWN` for every row and returns **0 rows**!

---

### D. `IS NULL` / `IS NOT NULL`

```sql
SELECT * FROM customer WHERE prime_status IS NULL;
SELECT * FROM customer WHERE prime_status IS NOT NULL;
```

> **Classic SQL trap:** Never write `WHERE prime_status = NULL`. In SQL's 3-valued logic (`TRUE`, `FALSE`, `UNKNOWN`), comparing anything with `=` or `!=` to `NULL` yields `UNKNOWN`, so `WHERE col = NULL` always returns **zero rows**. Always use `IS NULL` / `IS NOT NULL`.

---

### E. Pattern Matching with `LIKE` Wildcards (`%` and `_`)

| Wildcard | Meaning | Example | Matches |
|---|---|---|---|
| `%` | Zero or more characters (`0..n`) | `'A%'` | `'A'`, `'An'`, `'Alice'` |
| `_` | Exactly **one** character | `'_a%'` | `'Sam'`, `'Rahul'`, not `'a'` |

```sql
-- Names whose second-to-last character is 'p' followed by any 1 character
SELECT * FROM customer WHERE name LIKE '%p_';
```

---

## 4. Sorting with `ORDER BY`

Sorts the result set after filtering/grouping.
- `ASC` = Ascending (default if omitted)
- `DESC` = Descending

```sql
SELECT * FROM customer ORDER BY name DESC;

-- Multi-column sort: country A->Z, then highest age first within each country
SELECT * FROM customer ORDER BY country ASC, age DESC;
```

---

## 5. `DISTINCT`

Returns only unique values (removes duplicate rows from the output):

```sql
SELECT DISTINCT country FROM customer;

-- Distinct combinations of (country, city)
SELECT DISTINCT country, city FROM customer;
```

---

## 6. `GROUP BY` & Aggregation Functions

`GROUP BY` collapses rows sharing the same column value(s) into a single summary row per group, typically paired with an aggregate function:

| Aggregate | Meaning | `NULL` behavior |
|---|---|---|
| `COUNT(*)` | Total rows in the group | Includes `NULL`s |
| `COUNT(col)` | Rows where `col` is not `NULL` | Skips `NULL`s |
| `SUM(col)` | Sum of values | Skips `NULL`s |
| `AVG(col)` | Mean of non-null values | Skips `NULL`s |
| `MIN(col)` / `MAX(col)` | Minimum / Maximum value | Skips `NULL`s |

```sql
SELECT country, COUNT(cust_id) AS total_customers
FROM customer
GROUP BY country;
```

### Important `GROUP BY` Rules
1. **Non-aggregated `SELECT` columns must appear in `GROUP BY`:**  
   If you select `c1, c2, COUNT(*)`, you must `GROUP BY c1, c2`. (Otherwise, which row's `c2` should SQL show for a group of 100 rows?)
2. **`GROUP BY` without aggregates acts like `DISTINCT`:**  
   `SELECT country FROM customer GROUP BY country;` returns the same distinct countries as `SELECT DISTINCT country FROM customer;`.

---

## 7. Filtering Groups with `HAVING` (`WHERE` vs. `HAVING`)

```sql
SELECT country, COUNT(cust_id) AS total_customers
FROM customer
WHERE age >= 18
GROUP BY country
HAVING COUNT(cust_id) > 50;
```

| Feature | `WHERE` | `HAVING` |
|---|---|---|
| **Filters** | Individual rows | Groups created by `GROUP BY` |
| **When it runs** | **Before** `GROUP BY` | **After** `GROUP BY` |
| **Can use aggregates (`COUNT`, `SUM`)?** | No | Yes |
| **Usable in `UPDATE` / `DELETE`?** | Yes | No (`SELECT` only) |
| **Requires `GROUP BY`?** | No | Normally yes (without `GROUP BY`, treats entire table as 1 group) |

---

## 8. Quick Check (Practice Questions)

1. Given `employees(id, name, department, salary, manager_id)`:
   - Write a query to find all employees whose name starts with `'S'` and has **at least 3 characters** (`LIKE`).
   - Write a query to find employees who have **no manager** (`manager_id` is empty).
2. Why does `SELECT department, COUNT(*) FROM employees WHERE COUNT(*) > 5 GROUP BY department;` fail, and how do you fix it?
3. What is the difference between `COUNT(*)` and `COUNT(manager_id)` if 3 out of 10 employees have `manager_id = NULL`?
4. Suppose `users` has ages `10, 18, 25, NULL`. Which rows are returned by:
   ```sql
   SELECT * FROM users WHERE age BETWEEN 18 AND 25;
   ```
   and why isn't `NULL` included?
