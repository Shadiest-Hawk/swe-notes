# 02. Managing Databases, Constraints & `ALTER` Operations

> Based on the **Managing DB (DDL)**, **Constraints (DDL)**, and **Alter Operations** sections of [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf).

---

## 1. Managing Databases (DDL)

Before creating tables, you typically create or select a database (also called a **schema** in some RDBMSs).

```sql
-- 1. Create a database safely (won't error if it already exists)
CREATE DATABASE IF NOT EXISTS shop_db;

-- 2. Switch to that database so subsequent commands run inside it
USE shop_db;

-- 3. Inspect databases and tables (MySQL syntax)
SHOW DATABASES;
SHOW TABLES;

-- 4. Delete an entire database safely
DROP DATABASE IF EXISTS shop_db;
```

> **Dialect note:** `USE`, `SHOW DATABASES`, and `SHOW TABLES` are MySQL-specific commands. In PostgreSQL, you use `\c shop_db`, `\l`, and `\dt` in `psql`; in SQLite, a database is simply a local `.db` file.

---

## 2. Table Constraints (DDL)

**Constraints** are rules enforced by the RDBMS at the column or table level to guarantee data integrity—so invalid or inconsistent rows are rejected before they ever enter the table.

### Summary of Core Constraints

| Constraint | Allows `NULL`? | Allows Duplicates? | Max Per Table | Purpose |
|---|---|---|---|---|
| `PRIMARY KEY` | No | No | 1 (can span multiple columns) | Uniquely identifies each row |
| `FOREIGN KEY` | Yes (unless `NOT NULL`) | Yes (unless also `UNIQUE`) | Many | Links a row to a row in another (or the same) table |
| `UNIQUE` | Yes (multiple `NULL`s allowed in SQL) | No | Many | Prevents duplicate non-null values (e.g., `email`) |
| `NOT NULL` | No | Yes | Many | Requires a value on every insert/update |
| `CHECK` | Passes if expression evaluates to `TRUE` or `UNKNOWN` (`NULL`) | Yes | Many | Enforces a boolean rule (e.g., `age > 12`) |
| `DEFAULT` | Used only when column is omitted on `INSERT` | Yes | Many | Supplies a fallback value automatically |

---

### A. `PRIMARY KEY`

Uniquely identifies every tuple (row) in a table.
- Automatically enforces **both `NOT NULL` and `UNIQUE`**.
- Only **one** `PRIMARY KEY` per table (though it can be a **composite primary key** across two or more columns, e.g., `PRIMARY KEY (student_id, course_id)`).

```sql
CREATE TABLE customer (
    id INT PRIMARY KEY,
    name VARCHAR(100) NOT NULL
);
```

---

### B. `FOREIGN KEY`

Establishes a parent–child relationship (**referential integrity**) between two tables: a column in the child table must reference a `PRIMARY KEY` (or `UNIQUE` key) in the parent table.
- A table can have **any number** of foreign keys.
- Prevents inserting an `order` with a `cust_id` that does not exist in `customer`.

```sql
CREATE TABLE orders (
    id INT PRIMARY KEY,
    delivery_date DATE,
    order_placed_date DATE,
    cust_id INT,
    FOREIGN KEY (cust_id) REFERENCES customer(id)
);
```

> **Tip:** Avoid naming a table `ORDER` without backticks/quotes—`ORDER` is a reserved SQL keyword (used in `ORDER BY`), which causes syntax errors in most engines. Use `orders` instead.

#### Can a column be both `PRIMARY KEY` and `FOREIGN KEY`?
**Yes!** Two classic cases:
1. **1-to-1 extension table:** `user_profiles(user_id PK/FK -> users(id))` ensures each user has at most one profile row.
2. **Many-to-many junction table:** `enrollments(student_id, course_id)` where `(student_id, course_id)` is the composite `PRIMARY KEY`, and each column individually is a `FOREIGN KEY` referencing `students(id)` and `courses(id)`.

---

### C. `UNIQUE`

Ensures all non-null values in a column are distinct.
- Unlike `PRIMARY KEY`, a table can have **multiple `UNIQUE` columns**, and `UNIQUE` columns **can hold `NULL`** (in standard SQL/MySQL/PostgreSQL, two `NULL`s do not violate `UNIQUE` because `NULL != NULL`).

```sql
CREATE TABLE customer (
    id INT PRIMARY KEY,
    email VARCHAR(255) UNIQUE,
    phone VARCHAR(20) UNIQUE
);
```

---

### D. `CHECK`

Validates every inserted or updated value against a boolean condition.

```sql
CREATE TABLE customer (
    id INT PRIMARY KEY,
    age INT,
    CONSTRAINT age_check CHECK (age > 12)
);
```
- Naming the constraint (`CONSTRAINT age_check`) is optional—if omitted (`CHECK (age > 12)`), the RDBMS generates a default name, though explicit names make debugging and dropping constraints much easier.

> **Watch out for `NULL` with `CHECK`:** If `age` is `NULL`, `age > 12` evaluates to `UNKNOWN`, and SQL `CHECK` constraints **allow** `UNKNOWN` unless you also add `NOT NULL`.

---

### E. `DEFAULT`

Assigns a value automatically when an `INSERT` omits that column.

```sql
CREATE TABLE account (
    id INT PRIMARY KEY,
    saving_rate DOUBLE NOT NULL DEFAULT 4.25
);
```

---

## 3. `ALTER TABLE` Operations (DDL)

`ALTER TABLE` modifies the structure (schema) of an **existing** table without dropping and recreating it.

### 1. `ADD` — Add new column(s)
```sql
ALTER TABLE customer ADD age INT NOT NULL DEFAULT 0;

-- Adding multiple columns at once (MySQL)
ALTER TABLE customer
    ADD city VARCHAR(100),
    ADD country VARCHAR(100);
```

### 2. `MODIFY` — Change a column's datatype or constraints *(MySQL)*
```sql
-- Change VARCHAR to CHAR(1024)
ALTER TABLE customer MODIFY name CHAR(1024);
```
*(In PostgreSQL, the equivalent is `ALTER TABLE customer ALTER COLUMN name TYPE CHAR(1024);`)*

### 3. `CHANGE COLUMN` — Rename a column AND redefine its type *(MySQL)*
```sql
ALTER TABLE customer CHANGE COLUMN name customer_name VARCHAR(1024);
```
*(In modern MySQL 8+ and PostgreSQL, if you only want to rename without changing the type, you can write `ALTER TABLE customer RENAME COLUMN name TO customer_name;`)*

### 4. `DROP COLUMN` — Permanently remove a column and its data
```sql
ALTER TABLE customer DROP COLUMN middle_name;
```

### 5. `RENAME TO` — Rename the table itself
```sql
ALTER TABLE customer RENAME TO customer_details;
```

---

## 4. Quick Check (Practice Questions)

1. What are **two** key differences between a `PRIMARY KEY` and a `UNIQUE` constraint?
2. Suppose `orders.cust_id` is a `FOREIGN KEY` referencing `customer(id)`. What happens if you try to `INSERT` an order with `cust_id = 999`, and customer `999` does not exist?
3. If a table has `age INT CHECK (age >= 18)` (without `NOT NULL`), will `INSERT INTO users (id, age) VALUES (1, NULL);` succeed or fail? Why?
4. Write the SQL `CREATE TABLE` statement for a `students` table with:
   - `id` as an integer `PRIMARY KEY`
   - `email` as a `VARCHAR(255)` that cannot be duplicated
   - `gpa` as a `DECIMAL(3, 2)` that defaults to `0.00` and must be between `0.00` and `4.00`
