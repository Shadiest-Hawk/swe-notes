# 04. Modifying Data (`DML`) & Referential Actions

> Based on the **Data Manipulation Language (DML)** section of [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf).

---

## 1. `INSERT`

Adds one or more new rows (tuples) into a table.

```sql
-- Insert a single row
INSERT INTO student (id, name, class)
VALUES (1, 'Aarav', 10);

-- Insert multiple rows in one statement
INSERT INTO student (id, name, class)
VALUES
    (2, 'Diya', 10),
    (3, 'Kabir', 11);
```

### Best Practices
- **Always specify the column list** `(id, name, class)` instead of relying on positional `INSERT INTO student VALUES (...)`. If someone later adds a column via `ALTER TABLE`, positional inserts break.
- Any column omitted from the column list gets its `DEFAULT` value (or `NULL` if nullable; if `NOT NULL` with no `DEFAULT`, the insert errors).

---

## 2. `UPDATE`

Modifies existing rows in a table.

```sql
-- Update specific row(s)
UPDATE student
SET class = 12, name = 'Aarav Sharma'
WHERE id = 1;

-- Update EVERY row in the table (no WHERE clause)
UPDATE student
SET standard = standard + 1;
```

> **Safety tip:** Always double-check your `WHERE` clause (or test it with a `SELECT` first) before running `UPDATE` or `DELETE`—omitting `WHERE` silently modifies every row in the table!

---

## 3. `DELETE`

Removes rows from a table.

```sql
-- Delete specific row(s)
DELETE FROM student WHERE id = 1;

-- Delete ALL rows (keeps table structure)
DELETE FROM student;
```

> Remember from Lesson 01: `DELETE FROM table_name;` deletes row-by-row and can be rolled back inside a transaction, whereas `TRUNCATE TABLE table_name;` drops and reallocates the table's data pages.

---

## 4. Referential Integrity Actions (`CASCADE` & `SET NULL`)

Suppose `orders.cust_id` is a `FOREIGN KEY` referencing `customer(id)`.  
What happens when a parent row in `customer` is **updated** (its `id` changes) or **deleted**?

By default (`RESTRICT` / `NO ACTION`), the RDBMS **blocks** updating or deleting the parent row if any child row in `orders` still references it. You can override this behavior on the `FOREIGN KEY` constraint:

### A. `ON DELETE CASCADE`
If a parent row is deleted, **all referencing child rows are automatically deleted too**.

```sql
CREATE TABLE orders (
    order_id INT PRIMARY KEY,
    delivery_date DATE,
    cust_id INT,
    FOREIGN KEY (cust_id) REFERENCES customer(id)
        ON DELETE CASCADE
);
```
- **When to use:** Child records cannot meaningfully exist without the parent (e.g., deleting a user also deletes their `sessions` or `cart_items`).

### B. `ON DELETE SET NULL`
If a parent row is deleted, referencing child rows **stay in the table**, and their foreign key column is automatically set to **`NULL`**.

```sql
CREATE TABLE orders (
    order_id INT PRIMARY KEY,
    delivery_date DATE,
    cust_id INT,
    FOREIGN KEY (cust_id) REFERENCES customer(id)
        ON DELETE SET NULL
);
```
- **When to use:** You want to preserve historical child records (e.g., keeping `orders` for accounting even if a `customer` account is deleted, or setting `employees.manager_id = NULL` when a manager leaves).
- **Important requirement:** The foreign key column (`cust_id`) **must allow `NULL`**—combining `NOT NULL` (or `PRIMARY KEY`) with `ON DELETE SET NULL` will fail!

### C. `ON UPDATE CASCADE`
If a parent row's `PRIMARY KEY` changes, the child table's `FOREIGN KEY` column **automatically updates** to the new value.

```sql
CREATE TABLE orders (
    order_id INT PRIMARY KEY,
    delivery_date DATE,
    cust_id INT,
    FOREIGN KEY (cust_id) REFERENCES customer(id)
        ON UPDATE CASCADE
        ON DELETE CASCADE
);
```

### Summary of Foreign Key Actions

| Action | On Parent `DELETE` | On Parent `UPDATE` (PK changed) |
|---|---|---|
| `RESTRICT` / `NO ACTION` *(default)* | Error if child rows exist | Error if child rows exist |
| `CASCADE` | Deletes child rows | Updates child FK to new value |
| `SET NULL` | Sets child FK to `NULL` | Sets child FK to `NULL` |
| `SET DEFAULT` *(PostgreSQL/SQLite; not InnoDB)* | Sets child FK to column's `DEFAULT` | Sets child FK to column's `DEFAULT` |

---

## 5. `REPLACE` *(MySQL-specific)*

`REPLACE` is a MySQL extension for "insert or replace" based on `PRIMARY KEY` or `UNIQUE` conflicts:

```sql
-- Syntax 1: VALUES form
REPLACE INTO student (id, class)
VALUES (4, 3);

-- Syntax 2: SET form (MySQL only)
REPLACE INTO student
SET id = 4, class = 3;
```

### How `REPLACE` Actually Works (Gotcha!)
1. **No PK/UNIQUE conflict:** Inserts a brand-new row (just like `INSERT`).
2. **PK/UNIQUE conflict exists:** MySQL does **NOT** run an `UPDATE`—it **DELETES** the old conflicting row and **INSERTS** a new row!
   - Any columns you omitted in `REPLACE` (e.g., `name`) will **NOT** keep their old values—they reset to `DEFAULT` or `NULL`!
   - If you want to update only specific columns on conflict while keeping the rest, use `INSERT ... ON DUPLICATE KEY UPDATE ...` (MySQL) or `INSERT ... ON CONFLICT DO UPDATE ...` (PostgreSQL/SQLite).

---

## 6. Quick Check (Practice Questions)

1. Given `customer(id, name)` and `orders(order_id, amount, cust_id)` where `cust_id` references `customer(id)`:
   - You want to keep order history in `orders` for financial auditing even if a customer deletes their account. Which `ON DELETE` option should you choose?
   - What constraint on `orders.cust_id` would make that `ON DELETE` option invalid?
2. A table `users(id PK, name, role DEFAULT 'member')` currently has row `(1, 'Neha', 'admin')`.  
   If you run `REPLACE INTO users (id, name) VALUES (1, 'Neha');` in MySQL, what will `role` become (`'admin'` or `'member'`) and why?
3. Look at this query:
   ```sql
   UPDATE employees SET salary = salary * 1.10;
   ```
   What happens when you run it, and how would you restrict it to only the `'Engineering'` department?
4. Suppose `departments(dept_id PK, name)` has `dept_id = 10` and `employees(emp_id PK, name, dept_id FK)` has 5 employees with `dept_id = 10`. With `ON UPDATE CASCADE`, what happens if you run:
   ```sql
   UPDATE departments SET dept_id = 100 WHERE dept_id = 10;
   ```
