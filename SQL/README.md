# SQL (Structured Query Language)

Notes and practice exercises for learning **SQL as a query language**, structured around [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf).

> **Key distinction:** SQL is the **language** used to define, query, and manipulate relational data. An RDBMS (such as MySQL, PostgreSQL, or SQLite) is the **database software** that stores the data and executes SQL commands.

---

## Study Roadmap

| # | Module | Topics Covered | Status |
|---|---|---|---|
| 01 | [SQL Fundamentals & Data Types](./01-fundamentals-and-datatypes.md) | SQL vs RDBMS/MySQL, CRUD, Data Types, Command Categories (DDL, DQL/DRL, DML, DCL, TCL) | Done |
| 02 | [Managing DBs, Constraints & `ALTER`](./02-managing-dbs-constraints-and-alter.md) | `CREATE/USE/DROP/SHOW`, `PRIMARY KEY`, `FOREIGN KEY`, `UNIQUE`, `CHECK`, `DEFAULT`, `ALTER TABLE` | Done |
| 03 | [Querying Data (`DRL / DQL`)](./03-querying-data-drl.md) | `SELECT`, `DUAL`, `WHERE`, `BETWEEN`, `IN`, `IS NULL`, `LIKE`, `ORDER BY`, `GROUP BY`, Aggregates, `DISTINCT`, `HAVING` | Done |
| 04 | [Modifying Data (`DML`) & Cascades](./04-modifying-data-dml.md) | `INSERT`, `UPDATE`, `DELETE`, `REPLACE`, `ON UPDATE CASCADE`, `ON DELETE CASCADE`, `ON DELETE SET NULL` | In Progress |
| 05 | Joins & Set Operations | `INNER`, `LEFT`, `RIGHT`, `FULL`, `CROSS`, `SELF` Joins, Aliases, `UNION`, `INTERSECT`, `MINUS` | Pending |
| 06 | Subqueries & Views | Nested & Correlated Subqueries (`WHERE`, `FROM`, `SELECT`), Joins vs Subqueries, `VIEW`s | Pending |
| 07 | *(Bonus)* CTEs & Window Functions | `WITH` (CTEs), `ROW_NUMBER`, `RANK`, `DENSE_RANK`, `OVER (PARTITION BY ...)` | Pending |

---

## Resources

- Source lecture notes: [SQL_Lecture_Notes.pdf](./Resources/SQL_Lecture_Notes.pdf)
