# 01. SQL Fundamentals, RDBMS & Data Types

> Based on Section 1 of [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf).

---

## 1. What Is SQL?

**SQL (Structured Query Language)** is a standardized query language used to access, define, and manipulate data stored in relational tables.

- **SQL is NOT a database.** It is the *language* you send to a database system.
- SQL communicates with data primarily through **CRUD** operations:
  1. **CREATE** — Insert new rows (tuples) into a table (`INSERT`).
  2. **READ** — Query existing rows from tables (`SELECT`).
  3. **UPDATE** — Modify existing values in rows (`UPDATE`).
  4. **DELETE** — Remove specific rows or all rows from a table (`DELETE`).

---

## 2. What Is an RDBMS? (SQL vs. MySQL)

An **RDBMS (Relational Database Management System)** is the software that implements the relational model—storing data in tables (relations) made of rows (tuples) and columns (attributes), and executing SQL against them.

Examples of RDBMS software:
- **MySQL** (open-source, used in the lecture notes)
- **PostgreSQL**
- **SQLite**
- **Microsoft SQL Server**
- **Oracle Database**

### Client-Server Model

Most RDBMS engines (like MySQL and PostgreSQL) run on a **client-server** architecture:
- **Server:** Manages storage, indexing, transactions, security, and query execution.
- **Client:** A CLI (`mysql`, `psql`), GUI tool, or backend application that sends SQL statements to the server and receives results.

### SQL vs. MySQL (Common Interview Question)

| Aspect | SQL | MySQL |
|---|---|---|
| **What it is** | A query language (the standard) | An open-source RDBMS (the software) |
| **Role** | Defines *how* you ask for or modify data | Stores, manages, and administers the database using SQL |
| **Changes?** | Standardized syntax (ANSI/ISO SQL) with minor dialects | Specific product with its own engine features, tools, and extensions |

---

## 3. SQL Data Types

Every column in a relational table must declare a data type so the RDBMS knows what kind of values are allowed and how to store them efficiently.

### A. String / Binary Types

| Data Type | Capacity / Range | Notes |
|---|---|---|
| `CHAR(n)` | Fixed length, `0` to `255` chars | Pads shorter strings with spaces. Fast for fixed-width codes (e.g., country code `CHAR(2)`). |
| `VARCHAR(n)` | Variable length, up to `255` (or `65,535` bytes in modern MySQL) | Uses storage proportional to actual string length + 1–2 length bytes. Prefer over `CHAR` for names, emails, etc. |
| `TINYTEXT` | Up to `255` chars | Variable-length small text |
| `TEXT` | Up to `65,535` chars (~64 KB) | Standard long text (descriptions, posts) |
| `MEDIUMTEXT` | Up to `16,777,215` chars (~16 MB) | Large documents |
| `LONGTEXT` | Up to `4,294,967,295` chars (~4 GB) | Very large text |
| `BLOB` / `MEDIUMBLOB` / `LONGBLOB` | Binary Large Objects (64 KB / 16 MB / 4 GB) | Raw binary bytes (files, images—though in production these usually live in object storage like S3, not in DB rows). |

> **Rule of thumb:** Prefer variable-length types like `VARCHAR` for variable text because they only consume space for the actual data stored rather than padding to the maximum width.

---

### B. Numeric Types

Size hierarchy: `TINYINT` < `SMALLINT` < `MEDIUMINT` < `INT` < `BIGINT`.

| Data Type | Signed Range | Notes |
|---|---|---|
| `TINYINT` | `-128` to `127` | 1 byte |
| `SMALLINT` | `-32,768` to `32,767` | 2 bytes |
| `MEDIUMINT` | `-8,388,608` to `8,388,607` | 3 bytes (MySQL-specific) |
| `INT` | `-2,147,483,648` to `2,147,483,647` | 4 bytes |
| `BIGINT` | `-9,223,372,036,854,775,808` to `9,223,372,036,854,775,807` | 8 bytes; common for high-scale primary keys (`id`) |
| `FLOAT` | Approximate decimal (~7 digits / 23-bit mantissa) | Binary floating-point; subject to rounding errors |
| `DOUBLE` | Approximate decimal (~15 digits / 53-bit mantissa) | Higher precision floating-point, still approximate |
| `DECIMAL(p, s)` | Exact fixed-point decimal (`p` total digits, `s` decimal places) | Stored as exact base-10 digits (not binary float). **Always use `DECIMAL` for money/currency**, never `FLOAT`/`DOUBLE`. |

**`UNSIGNED` modifier (MySQL):**  
Adding `UNSIGNED` shifts the range to start at `0`, doubling the positive upper bound (e.g., `TINYINT UNSIGNED` holds `0` to `255`, `INT UNSIGNED` holds `0` to `4,294,967,295`). Good for non-negative quantities like age, stock count, or auto-increment IDs.

---

### C. Date, Time & Special Types

| Data Type | Format / Behavior | Notes |
|---|---|---|
| `DATE` | `YYYY-MM-DD` | Calendar date only |
| `TIME` | `HH:MM:SS` | Time of day or elapsed duration |
| `DATETIME` | `YYYY-MM-DD HH:MM:SS` | Date + time, no timezone conversion |
| `TIMESTAMP` | `YYYY-MM-DD HH:MM:SS` (displayed) / UTC epoch internally | Stored in UTC and converted to session timezone on retrieval (range: 1970–2038 in 32-bit MySQL) |
| `ENUM('a', 'b', ...)` | One of a preset list of strings | Compact storage, enforces allowed values |
| `SET('a', 'b', ...)` | Zero, one, or many from a preset list | Bitmask-backed multi-select values |
| `BOOLEAN` | `0` (`FALSE`) / `1` (`TRUE`) | Alias for `TINYINT(1)` in MySQL |
| `BIT(n)` | `n` up to `64` bits | Stores raw bit flags |

---

## 4. Types of SQL Commands (The 5 Sublanguages)

SQL commands are grouped by what aspect of the database they act on:

```text
SQL Commands
├── DDL (Data Definition Language)     ──► Structure / Schema   (CREATE, ALTER, DROP, TRUNCATE, RENAME)
├── DRL/DQL (Data Retrieval / Query)   ──► Reading Data         (SELECT)
├── DML (Data Manipulation Language)   ──► Modifying Rows       (INSERT, UPDATE, DELETE)
├── DCL (Data Control Language)        ──► Permissions          (GRANT, REVOKE)
└── TCL (Transaction Control Language) ──► Transaction Boundaries (START TRANSACTION, COMMIT, ROLLBACK, SAVEPOINT)
```

### 1. DDL — Data Definition Language
Defines or changes the **schema** (tables, columns, databases, views). Usually auto-commits in MySQL.
- `CREATE` — Create a database, table, or view.
- `ALTER TABLE` — Modify table structure (add/drop/rename columns, change column type).
- `DROP` — Permanently delete an entire table, view, or database (structure + data).
- `TRUNCATE` — Remove **all rows** from a table while keeping its structure intact.
- `RENAME` — Rename a table or database object.

### 2. DRL / DQL — Data Retrieval / Query Language
Retrieves data from tables without modifying it.
- `SELECT` — Read and filter/aggregate/join data.

### 3. DML — Data Manipulation Language
Modifies the **rows (data)** inside existing tables.
- `INSERT` — Add new rows.
- `UPDATE` — Change column values in existing rows.
- `DELETE` — Remove specific rows (or all rows if no `WHERE` clause is given).

### 4. DCL — Data Control Language
Manages user access and permissions.
- `GRANT` — Give privileges (e.g., `SELECT`, `INSERT`) to a user/role.
- `REVOKE` — Remove previously granted privileges.

### 5. TCL — Transaction Control Language
Groups DML operations into atomic units of work.
- `START TRANSACTION` (or `BEGIN`) — Start a transaction block.
- `COMMIT` — Permanently save all changes made in the transaction.
- `ROLLBACK` — Undo changes made since `START TRANSACTION` (or back to a savepoint).
- `SAVEPOINT` — Mark an intermediate checkpoint inside a transaction to roll back to partially.

---

## 5. Key Interview Distinction: `DELETE` vs. `TRUNCATE` vs. `DROP`

| Feature | `DELETE` (DML) | `TRUNCATE` (DDL) | `DROP` (DDL) |
|---|---|---|---|
| **What it removes** | Specific rows (`WHERE`) or all rows | Always **all** rows | All rows **and** the table definition |
| **Supports `WHERE`?** | Yes | No | No |
| **Table still exists?** | Yes | Yes | No |
| **Speed** | Slower (logs each row deletion) | Faster (deallocates data pages) | Fastest |
| **Rollback inside transaction?** | Yes | No in MySQL (implicit commit); Yes in PostgreSQL | No in MySQL; Yes in PostgreSQL |

---

## 6. Quick Check (Practice Questions)

Try answering these before moving to Lesson 02:

1. Why should a banking application store account balances as `DECIMAL(12, 2)` instead of `FLOAT` or `DOUBLE`?
2. If you want to delete only rows where `status = 'inactive'` from an `orders` table, which command do you use (`DELETE`, `TRUNCATE`, or `DROP`) and why?
3. What is the difference between `CHAR(10)` and `VARCHAR(10)` when storing the string `'SQL'`?
4. Which SQL sublanguage (`DDL`, `DML`, `DQL`, `DCL`, `TCL`) does each belong to?
   - `ALTER TABLE users ADD COLUMN age INT;`
   - `ROLLBACK;`
   - `GRANT SELECT ON orders TO analyst;`
   - `UPDATE users SET age = 25 WHERE id = 1;`
