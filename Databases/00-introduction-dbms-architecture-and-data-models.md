# 00. Introduction & Architecture

> Based on LEC-1 and LEC-2 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf)

> **Interview TL;DR:** Data is raw, unorganised facts; information is data processed, organised and given context so someone can decide. A database is the stored collection; a DBMS is the interrelated data **plus** the programs that store, retrieve, update and protect it conveniently and efficiently. File-processing systems repeat data inconsistently, make ad-hoc questions hard, scatter incompatible files, bury integrity rules in programs, cannot finish multi-file work atomically, mishandle simultaneous users, and secure data only crudely — the seven DBMS advantages are the fixes for exactly those seven pains. The three-schema architecture (physical → logical → view) hides storage behind one shared design and many personalised views, giving physical data independence. Around that sit DDL (define schema/constraints), DML (query/update), host-language APIs such as ODBC/JDBC, the DBA who controls schema, storage, authorisation and maintenance, and 1-/2-/3-tier deployment — where "three tiers" (machines/servers) must never be confused with "three schemas" (levels of abstraction).

---

## 1. Data, information, and why the distinction matters

### 1.1 Data: raw facts with no purpose of their own

> **Data** is a collection of raw, unorganised facts and details — text, observations, figures, symbols, descriptions.

Three properties from the definition, each worth saying out loud in an interview:

1. **No specific purpose and no significance by itself.** `"78"`, `"Pune"`, `"DBMS"` are facts; nothing follows from them alone.
2. **Recorded, not yet meaningful.** Data can be stored (it is measured in **bits and bytes**, the basic units of computer storage and processing) but carries no meaning until it is processed.
3. **Individual, sometimes unrelated points.** One marks register, one attendance sheet and one fee receipt do not yet tell a story; they sit in different piles saying unrelated things.

### 1.2 Two types of data

| Type | Means | University example | Can you do arithmetic on it? |
|---|---|---|---|
| **Quantitative** | Numerical form; measurable/countable | Exam mark `78`, attendance `41/60`, fee `₹25,000`, 100 enrolled students | Yes — average marks, total fees, count students |
| **Qualitative** | Descriptive, **not** numerical | Student name, gender, hair colour, remark `"needs practice in viva"` | No — it classifies or describes |

> ⚠️ **Trap:** Quantitative vs qualitative is about *form* (number vs description), not importance. Qualitative data (a student's department, an examiner's remark) drives decisions constantly; it just isn't averaged.

### 1.3 Information: processed, organised, structured data

> **Information** is processed, organised and structured data. It provides the context of the data, enables decision-making, and is what processed data looks like once it makes sense to us.

Information is **extracted** from data by analysing and interpreting pieces of it. The lecture's example: a raw list of everyone living in a locality is *data*; analysing it to conclude "there are 100 senior citizens, the sex ratio is 1.1, newborn babies are 100" produces *information*.

Our running example — a **university records system** — makes it concrete:

| Raw data pile | After processing | Information a decision-maker can use |
|---|---|---|
| Marks sheets: `101 → 78`, `102 → 35`, `103 → 41`, … | Count marks below 40 per course | "42 of 60 CS students scored below 40 in DBMS — the mid-semester test, or the teaching of that unit, needs attention" |
| Attendance registers, day by day | Attendance % per student, per weekday | "Section B attendance drops sharply on Mondays — check the timetable clash" |
| Fee receipts in lakhs of rupees, unsorted | Paid / overdue list per student | "103 students still owe fees; 12 of them are final-year, so clear dues before hall tickets" |

Notice the pattern: in every row, **processing + context** (which course? which section? compared to what?) is what turned numbers into something actionable.

### 1.4 Data vs information, point by point

| # | Data | Information |
|---|---|---|
| 1 | A collection of facts | Puts those facts **into context** |
| 2 | Raw and unorganised | Organised (processed, structured) |
| 3 | Individual points, sometimes unrelated | Big-picture view of how the points fit together |
| 4 | Meaningless on its own | Meaningful once analysed and interpreted |
| 5 | Does not depend on information | **Depends on data** (information is extracted *from* data) |
| 6 | Typically graphs, numbers, figures, statistics | Typically words, language, thoughts, ideas |
| 7 | Not sufficient for decision-making | Decisions are made based on information |

Row 5 is the one-line dependency to remember: *data → (processing) → information → decision*. Skip the middle step and you have storage, not understanding.

---

## 2. Database and DBMS: two definitions interviewers will not let you blur

### 2.1 Database

> A **database** is an electronic place/system where data is stored in a way that it can be easily **accessed, managed, and updated**.

Emphasis on the last clause: a folder full of unsorted spreadsheets *stores* data, but it is not yet a database in this sense, because access/management/update are painful. The whole point of what follows is making those three verbs cheap.

### 2.2 DBMS

> A **database-management system (DBMS)** is a collection of **interrelated data** and a **set of programs to access those data**. The collection of data, usually referred to as the database, contains information relevant to an enterprise. The primary goal of a DBMS is to provide a way to store and retrieve database information that is both **convenient and efficient**.

Two common expansions of the same definition, both worth stating:

- A DBMS is *the database itself, along with all the software and functionality* around it.
- It performs the operations on the data: **addition (insertion), access (retrieval), updating, and deletion** — i.e. CRUD, but managed centrally.

### 2.3 Database vs DBMS vs database application

| Term | What it is | University example |
|---|---|---|
| **Database** | The interrelated stored data itself | The Student, Course, Enrolled, Fee tables and their rows |
| **DBMS** | The software that manages that data | PostgreSQL/MySQL/Oracle holding those tables, enforcing constraints, answering queries |
| **Database application** | A program (often with a UI) that talks to the DBMS | The student portal / admission desk app built on JDBC/SQL |

> ⚠️ **Trap:** People say "the DBMS" when they mean the database, and vice versa. The precise separation above — *data* vs *software that manages it* vs *app that uses it* — is a free mark whenever "What is a DBMS?" is asked, and it sets up §7 (host languages) and §8 (tiers) later.

---

## 3. Why not just files? The seven file-processing problems — and the seven DBMS answers

This is the heart of LEC-1. File-processing systems keep data in separate files, each usually owned by one program. The lecture lists **seven disadvantages** of that arrangement, notes they are *also* the seven advantages of a DBMS (the answer to "Why use a DBMS?"), and we will walk each one through the university.

### 3.1 The scene: the university before a DBMS

Imagine the university office run on separate files, written for separate programs:

| File | Program that owns it | What it repeats/stores |
|---|---|---|
| `admissions.txt` | Admission desk program | Student id, name, address, phone, department |
| `exam_results.csv` | Exam cell program | Student id, name, department, marks per course |
| `library_issues.dat` | Library program | Student id, name, book issued |
| `fees_register` | Accounts program | Student id, name, amount paid / due |

Every file was built for one job, by one programmer, at one time. Keep this table in mind — almost every pain below is one of its rows colliding with another.

### 3.2 Problem 1 — Data redundancy and inconsistency

The same fact — student **102 Priya's phone number and address** — is stored in *four* files. That repetitiveness is **redundancy**, and it is not just wasted disk:

- **Update anomaly, stepped through:** Priya changes her phone number.
  1. Admission desk updates `admissions.txt` → new number.
  2. Exam cell is never told → `exam_results.csv` still has the old number.
  3. Result SMS goes to the wrong phone; library notices go to the wrong address.
- The copies now **disagree**: that is **inconsistency**, and nothing in a file system detects it, because no file knows the others exist. A query run against different files can honestly return two different answers about the same student.

**DBMS answer:** store each fact **once**, centrally, and let every program read that one copy. (Precision point, §3.9: the DBMS *reduces* redundancy; intentional copies such as backups, replicas and derived totals still exist by design.)

### 3.3 Problem 2 — Difficulty in accessing data

A file system answers only the questions its programs were written to answer. Suppose the registrar asks, today:

> *"List CS students from Pune who scored below 40 in DBMS."*

- With files, someone must **write a new program**, open `admissions.txt` for city/department, open `exam_results.csv` for marks, and hand-join the two by hand. Days of work per question; and in the lecture's framing, conventional file systems had **no efficient way to process ad-hoc queries** at all.
- If the answer turns out to be needed weekly (a standing report), you now maintain that one-off program forever.

**DBMS answer:** a **query language** (DML, §6) lets you *state* the question ad hoc — `SELECT ... WHERE dept='CS' AND city='Pune' AND marks < 40` — and get the answer in seconds, with no new program written and no file formats touched.

### 3.4 Problem 3 — Data isolation

Because files were built independently, the same kind of data ends up **scattered across files in incompatible formats**:

- Fees live in a binary file only the accounts program can read; marks live in a spreadsheet; names live in a text file.
- Each program is written for **its own** file format, so data cannot be easily shared or combined across programs — the data is *isolated* in silos even though it describes the same students.

**DBMS answer:** one integrated, shared database with a uniform model (tables + constraints), so admissions, exam cell and library all read/write the same Student record through the same interface.

> ⚠️ **Terminology trap — two different "isolations":** Here, *data isolation* means **siloed, incompatible files**. It has nothing to do with *transaction isolation* (ACID's "I", concurrent transactions not tripping over each other — covered in `02-transactions-acid-and-isolation-levels.md`). If an interviewer says "isolation problem of file systems", they mean the silos.

### 3.5 Problem 4 — Integrity problems

Data should satisfy constraints: marks between 0 and 100, a roll number unique per student, enrolment only in courses that exist, a fee amount never negative. In a file system:

- Those constraints must be **coded inside every application program** that touches the file. The admission program checks roll uniqueness; the exam program (written later, by someone else) forgets → roll `150` gets entered twice, or a mark of `150` is stored.
- Adding a *new* rule ("a student may take at most 6 courses") means finding and editing **every** program that writes enrolments. Miss one, and the database is corrupt through that back door.

**DBMS answer:** constraints are declared **once**, centrally, in the schema (DDL, §6.2) — `PRIMARY KEY`, `CHECK (marks BETWEEN 0 AND 100)`, foreign keys — and the DBMS checks them **every time the database is updated**, whichever program issued the update. Integrity stops depending on every programmer remembering every rule.

### 3.6 Problem 5 — Atomicity problems

Some operations are really *one* operation made of several writes, and a failure in the middle must not leave half of it behind. University example — a student pays the semester fee **and** gets confirmed as enrolled:

1. Debit the student's payment / mark fee `PAID` in the accounts file.
2. Mark the enrolment `CONFIRMED` in the admissions file.

If the system crashes (power loss, program dies) **between** 1 and 2, the money is taken but the enrolment is unconfirmed — or vice versa. With files, *atomicity* (all-or-nothing) is each program's own problem: every program must invent its own crash-recovery, and most simply don't.

**DBMS answer:** the DBMS groups related statements into a **transaction** (§6.3 previews this; the full story is in `02-transactions-acid-and-isolation-levels.md`): either every statement commits or all effects are rolled back, enforced by the engine, not by each programmer.

### 3.7 Problem 6 — Concurrent-access anomalies

Files assume one user at a time. The moment two people work on the same record simultaneously, anomalies appear. Stepped example — **one seat left** in elective DBMS, two clerks enrol simultaneously:

1. Clerk A reads "seats left = 1", starts enrolling Asha.
2. Clerk B reads "seats left = 1" (A has not written yet), starts enrolling Ravi.
3. Both write back "seats left = 0", each believing their student got the seat.
4. Result: two enrolments, one seat — or one enrolment silently overwritten (**lost update**), depending on write order.

Also possible: one clerk reads a fee balance *while* another is half-way through updating it, seeing a value that never truly existed.

**DBMS answer:** the DBMS's concurrency control coordinates simultaneous access so transactions cannot corrupt each other's work (locking/MVCC — `03-concurrency-control-locking-and-deadlocks.md`). Correctness stops depending on office discipline.

### 3.8 Problem 7 — Security problems

A file system typically offers only coarse, whole-file protection (an OS password on the file or the program). But the university needs *graded* access:

- A teacher should see **her own class's marks**, not every student's, and not the fee file.
- A student should see **her own record**, not her classmates'.
- Nobody but accounts should touch fees.

Handing the exam-results file (password = whole file) to every teacher breaks all three rules at once.

**DBMS answer:** authorisation **per user/view/table** (§4.3, §7.2): each user/group is granted access only to the views and columns they need, and the DBMS enforces it on every access. Views double as a security mechanism (§4.5).

### 3.9 The mapping to memorise (and one precision correction)

| # | File-system problem | DBMS advantage (the fix) |
|---|---|---|
| 1 | Data redundancy and inconsistency | Store each fact once, centrally; one true copy |
| 2 | Difficulty in accessing data | Ad-hoc query language; no new program per question |
| 3 | Data isolation | One integrated database, shared across programs, one format/model |
| 4 | Integrity problems | Constraints declared once in schema, checked on every update |
| 5 | Atomicity problems | Transactions: all-or-nothing multi-statement work |
| 6 | Concurrent-access anomalies | Concurrency control coordinates simultaneous users |
| 7 | Security problems | Fine-grained authorisation; views hide what a user needn't see |

> ⚠️ **Precision correction (accuracy over the slide):** The lecture's "these 7 are also the advantages" is a framing, not magic. A DBMS *provides mechanisms* that make each fix possible; they are not automatic. Redundancy is reduced, not abolished (backups/replicas/derived data are intentional copies); integrity holds only for constraints actually declared; security holds only if authorisation is actually configured. And the DBMS itself costs complexity and overhead — for a tiny, single-user, throwaway store, a plain file (or an embedded file-based engine) can still be the right tool. Saying "DBMS gives you these *tools*" rather than "DBMS guarantees these *outcomes*" is the grown-up answer.

---

## 4. Three-schema architecture: three levels of abstraction

### 4.1 Why abstraction, and the one-sentence purpose

The major purpose of a DBMS is to provide users an **abstract view** of the data: the system **hides the details of how data is stored and maintained**. To simplify interaction, abstraction is applied through several levels.

> **Main objective of the three-level architecture:** enable **multiple users to access the same data with a personalised view, while storing the underlying data only once**.

Read that slowly — *same data, many views, stored once*. Every level below exists to make that sentence true.

### 4.2 The three levels

```text
                    ┌─────────────────────────────────────────────┐
  Students ────────▶│  VIEW / EXTERNAL LEVEL                       │
  Teachers ────────▶│  one subschema (view) per user group         │
  Admission clerk ─▶│  e.g. Teacher sees only her class's marks    │
  Principal ───────▶└──────────────────┬──────────────────────────┘
                                       │  views are derived from
                    ┌──────────────────▼──────────────────────────┐
                    │  LOGICAL / CONCEPTUAL LEVEL                   │
                    │  one conceptual schema: what data exists,     │
                    │  what relationships exist among it            │
                    │  Student, Course, Enrolled, Fee, ...          │
                    └──────────────────┬──────────────────────────┘
                                       │  implemented using
                    ┌──────────────────▼──────────────────────────┐
                    │  PHYSICAL / INTERNAL LEVEL                    │
                    │  how data is actually stored: blocks,         │
                    │  indexes, compression, encryption             │
                    └──────────────────┬──────────────────────────┘
                                       ▼
                              Stored data on disk
```

#### (a) Physical / internal level — *how* the data is stored

- The **lowest** level of abstraction; describes **how the data are stored**, using low-level data structures.
- It has a **physical schema** describing the physical storage structure: storage allocation (e.g. tree structures for files), data compression and encryption, which disk blocks hold what.
- **Goal: define algorithms that allow *efficient* access to data** — finding one student's row among lakhs should not mean scanning everything.
- **Who cares:** the DBMS itself and the DBA (storage engineers). End users and application programmers normally never see this level — and that is the point.

#### (b) Logical / conceptual level — *what* data exists

- The **conceptual schema** describes the database design at the conceptual level: **what data are stored, and what relationships exist among those data** ("a Student enrols in many Courses; each Course has one teacher").
- A user/programmer at this level **does not need to know about physical structures** — no blocks, no indexes, no file layout.
- The **DBA**, who must decide *what information to keep in the database*, works mainly at this level.
- **Goal: ease of use** — describe the enterprise's data and relationships directly, in terms the enterprise understands.

#### (c) View / external level — *each user's slice*

- The **highest** level aims to simplify each user's interaction by providing a **different view to different end-users**.
- Each **view schema** describes only the part of the database that a particular user group is interested in, and **hides the remaining database** from that group.
- At the external level a database typically contains **several schemas, sometimes called subschemas** — one per user group.
- Views therefore double as a **security mechanism**: hiding the rest of the database is how you stop a user reaching parts they should not (§3.8 pays off here).

University instance of the same stored data, three personalised views:

| User group | Their view (subschema) | Hidden from them |
|---|---|---|
| Student | Own enrolments, own marks, own fee status | Everyone else's records; internal storage |
| Teacher | Her class list, their marks in her courses | Fee file, other teachers' classes, storage details |
| Principal | Department-wise summaries, counts, totals | Individual row storage; most detail she didn't ask for |

### 4.3 The three levels side by side

| Level | Question it answers | Schema it has | Goal | Main user |
|---|---|---|---|---|
| Physical / internal | **How** is it stored? | Physical schema | Efficient access | DBMS internals, DBA |
| Logical / conceptual | **What** data + relationships exist? | Conceptual schema (one) | Ease of use; hide storage | DBA, programmers |
| View / external | **Which part** does this user see? | Several view schemas / subschemas | Personalise + protect | Each end-user group |

> ⚠️ **Trap:**## 5. Instances and schemas — the design vs the data, at two moments

### 5.1 Definitions

> The **collection of information stored in the database at a particular moment** is called an **instance** of the database.

> The **overall design** of the database is called the **database schema**.

Their relationship, in the lecture's three facts:

1. **Schema is a structural description of data.** It **doesn't change frequently**; **data may change frequently**.
2. **Analogy:** the schema corresponds to the **variable declarations (along with their types) in a program**. A declaration `int roll;` neither holds a value nor stops values changing — instances are the values.
3. There are three kinds of schema, matching §4: **physical schema, logical (conceptual) schema, and several view schemas (subschemas)**. The **logical schema matters most for application programs**, because programmers construct applications using the logical schema.

### 5.2 One tiny table, two moments (stepped)

Schema (fixed for months): `Student(student_id, name, dept)` — the *design*, no rows.

**Moment 1 — Monday 09:00 (instance #1):**

| student_id | name | dept |
|---|---|---|
| 101 | Asha | CS |
| 102 | Priya | CS |
| 103 | Arjun | EC |

**Events during Monday:** Priya changes department CS → EC; a new student Ravi (104) joins ME.

**Moment 2 — Monday 17:00 (instance #2):**

| student_id | name | dept |
|---|---|---|
| 101 | Asha | CS |
| 102 | Priya | **EC** ← updated |
| 103 | Arjun | EC |
| 104 | Ravi | **ME** ← inserted |

What changed and what didn't:

- **Instance changed** — rows inserted/updated/deleted; the *collection of information at that moment* is a different instance.
- **Schema did not change** — same three columns, same types, same design; no DDL was issued. (It would change only if, say, we added an `email` column or a brand-new `Library` table.)
- Every application written against `Student(student_id, name, dept)` kept working across both moments without modification — which is exactly the bridge to §5.3.

### 5.3 Data independence (physical)

> **Physical data independence:** a change to the **physical schema** should **not affect the logical schema or application programs**.

Stepped university example — performance tuning after the admissions rush:

1. Students complain the department-wise list is slow.
2. DBA/storage layer changes the *physical* organisation: adds a B-tree index on `Student(dept)`, reorganises how rows are laid out on disk, maybe compresses old records. **Physical schema changed.**
3. The conceptual schema is untouched: still `Student(student_id, name, dept)`.
4. Every application SQL statement (`SELECT ... WHERE dept = 'CS'`) is untouched and returns identical results — just faster, because the DBMS now finds rows via the index instead of scanning.

Same idea in the other direction (the lecture names physical independence explicitly; its sibling, **logical data independence**, is the principle that changing the *conceptual* schema — e.g. adding a nullable column — should not force existing external views/programs to be rewritten, because views insulate them). Data independence is the payoff of the whole three-level design in §4: **change how it's stored, or even what the design holds, without breaking the programs that use it.**

> ⚠️ **Trap:** Data independence ≠ "the data never changes". Instances (§5.2) change constantly; independence is about *schema changes at one level not rippling into programs at another level*.

---

## 6. Data models and database languages

### 6.1 Data models: the toolbox for describing the design

> A **data model** provides a way to describe the design of a database at the **logical level**: a collection of **conceptual tools for describing data, data relationships, data semantics, and consistency constraints**.

Note the four things a model must let you express: the data itself, how those data relate, what the data *mean* (semantics), and the rules they must obey (constraints). Examples named in the lecture:

| Data model | What it is | University flavour |
|---|---|---|
| **ER model** | High-level, conceptual drawing of entities, attributes, relationships | The blueprint sketch: Student —enrols→ Course (M:N), before any table exists |
| **Relational model** | Data organised as relations (tables), rows = relationships among values | `Student`, `Enrolled` tables the sketch becomes |
| **Object-oriented model** | Data as objects with methods, like classes | A `Student` object carrying its own operations |
| **Object-relational model** | Relational core extended with object features | Tables that can also hold structured/composite types |

Two clarifications that prevent common muddles:

- A data model lives at the **logical level**. It is the language you use to *state* the conceptual schema ("Student has a roll, a name, a department; a student may enrol in many courses") — it is not the physical storage, and it is not any one vendor's syntax.
- Models differ in *concepts*, not just notation: ER thinks in entities/relationships, the relational model thinks in sets of tuples. (The folder develops both: `05-relational-algebra-er-model-and-database-design-basics.md`, and the relational model in the SQL notes.)

### 6.2 DDL — define the schema and its constraints

> **DDL (Data Definition Language)** is used to **specify the database schema** — and to specify **consistency constraints, which must be checked every time the database is updated**.

That last clause is §3.5's fix made concrete: the rule lives next to the schema, and the DBMS enforces it on every insert/update/delete, no matter which program issued it.

```sql
CREATE TABLE Student (
    student_id INT PRIMARY KEY,                    -- entity constraint: unique, NOT NULL
    name       VARCHAR(100) NOT NULL,
    dept       VARCHAR(20)  NOT NULL,
    marks      INT CHECK (marks BETWEEN 0 AND 100) -- domain/consistency constraint
);
-- DDL also: ALTER TABLE ... ADD COLUMN email VARCHAR(...);  -- schema evolution (§5.3)
```

### 6.3 DML — query and update; the query language is part of it

> **DML (Data Manipulation Language)** is used to **express database queries and updates**. Data manipulation involves four operations: **retrieval** of information, **insertion** of new information, **deletion**, and **updating** existing information.

> A **query language** is the part of DML used to specify statements **requesting retrieval** of information.

```sql
-- Retrieval (query language)          -- Insertion
SELECT name FROM Student                INSERT INTO Student VALUES (104, 'Ravi', 'ME', 72);
WHERE dept = 'CS' AND marks < 40;

-- Update                              -- Deletion
UPDATE Student SET dept = 'EC'          DELETE FROM Student
WHERE student_id = 102;                 WHERE student_id = 104;
```

The four CRUD operations in §2.2 are exactly these four DML jobs. And §3.6's all-or-nothing need arrives as DML grouping:

```sql
BEGIN;   -- transaction: several DML statements, one logical unit
  UPDATE Fee       SET status = 'PAID'      WHERE student_id = 101;
  UPDATE Enrolled  SET confirmed = TRUE     WHERE student_id = 101;
COMMIT;  -- both effects land, or (on failure/ROLLBACK) neither does
```

> **Practically, both language features live in one database language — SQL.** DDL (`CREATE`, `ALTER`) defines; DML (`SELECT`, `INSERT`, `UPDATE`, `DELETE`) manipulates; you write both in SQL against the logical schema, never touching physical storage. That *is* data independence (§5.3) in daily clothing. (Transactions get their own note: `02-transactions-acid-and-isolation-levels.md`.)

---

## 7. Programs meeting the database: host languages, APIs, and the DBA

### 7.1 Host-language access (ODBC / JDBC in brief)

A database application is written in a **host language** (the lecture's examples: **C/C++, Java**) and interacts with the database by executing DML statements issued from inside the program — e.g. a module generating records (the lecture uses a payroll module) executing DML from the host language to fetch/maintain the rows it needs.

The bridge between program and DBMS is an **API** for sending DML/DDL statements to the database and retrieving results:

- **ODBC — Open Database Connectivity:** the Microsoft-originated standard API (classic home: C/C++ programs) for talking to a database through a driver.
- **JDBC — Java Database Connectivity:** the standard API for Java programs to execute SQL against a database and read back result sets.

Shape of the conversation, in three steps: the program **prepares/sends** a statement (`SELECT ... WHERE dept = ?`), the DBMS executes it against the logical schema, and the program **receives the result rows** to display or process. The program never opens a data file itself — that is §4's abstraction doing its job.

> ⚠️ **Precision correction:** The slide pairs "ODBC ↔ C" and "JDBC ↔ Java", but neither API is *confined* to that language: ODBC drivers exist for many languages, and JDBC is simply Java's standard way in. The examinable point is the pattern — *host program → standard API/driver → DBMS* — not a language lock-in.

### 7.2 The Database Administrator (DBA)

> A **DBA** is a person who has **central control of both the data and the programs that access those data**.

Note *central control*: the DBA is the institutional answer to §3's chaos — one role accountable for the shared database, instead of every programmer privately owning a file. The functions:

| DBA function | What it covers | University instance |
|---|---|---|
| **Schema definition** | Creating the initial schema (logical design) | Deciding the university keeps Student, Course, Enrolled, Fee tables with these attributes and relationships |
| **Storage structure and access methods** | Choosing physical organisation and how data is accessed | Indexing `Enrolled(course)` so "who takes DBMS?" is instant; laying out files on disk |
| **Schema and physical organisation modifications** | Evolving the design and its storage over time | Adding an `email` column; reorganising storage / adding compression before the new session (cf. §5.3 — done without breaking programs) |
| **Authorization control** | Granting/revoking access per user | Teachers see their class's marks; only accounts sees fees (§3.8, §4.2c) |
| **Routine maintenance** | Keeping the system healthy | **Periodic backups**, **security patches**, **upgrades** of the DBMS |

> ⚠️ **Trap:** "DBA" names a **role/function**, not merely a job title — in a small organisation one person may wear it part-time, and application programmers are *not* the DBA (they work *within* the schema and authorisations the DBA controls). Interviewers probe exactly this boundary.

---

## 8. Client–server application architectures: 1-tier, 2-tier, 3-tier

Setting: **client machines**, on which remote DB users work, and **server machines**, on which the database system runs. The tiers differ by *what runs where* — where the user interface, the business logic, and the database engine sit relative to each other.

### 8.1 The three architectures

**1-tier (T1).** The client, server and database are **all present on the same machine**. One program, one computer, database accessed directly (e.g. a desktop app over a local database file).

**2-tier (T2).** The application is partitioned into **two** components: a client machine, which **invokes database-system functionality at the server end through query-language statements**, and the database server. **API standards like ODBC and JDBC** (§7.1) carry the conversation between client and server. The client usually holds much of the application/business logic and talks SQL straight to the database.

**3-tier (T3).** The application is partitioned into **three logical components**: a **client machine that is just a frontend and makes no direct database calls**; an **application server** the client talks to; and the **database system**, which the application server (not the client) communicates with to access data. **Business logic — what action to take under what condition — lives in the application server itself.** This is the architecture the lecture flags as **best for WWW applications** (browser → web/app server → database).

```text
  1-TIER                      2-TIER                       3-TIER
  ┌──────────────────┐        ┌─────────┐   SQL/ODBC    ┌─────────┐  requests ┌──────────────┐   SQL   ┌────────────┐
  │ UI + logic + DB  │        │ Client  │──────────────▶│  DB     │           │ Front-end    │────────▶│ App server │──────▶│ DB server  │
  │ (one machine)    │        │ (UI +   │◀──────────────│ server  │           │ (UI only)    │◀────────│ (logic)    │◀──────│            │
  └──────────────────┘        │  logic) │   results     └─────────┘           └─────────┘  responses└──────────────┘       └────────────┘
                              └─────────┘                    client ──▶ app server ──▶ DB server
  client = server = DB        client ──▶ DB directly       client never touches the DB
```

### 8.2 Tier comparison

| Dimension | 1-tier | 2-tier | 3-tier |
|---|---|---|---|
| Machines involved | One (client = server = DB) | Client + DB server | Client (frontend) + app server + DB server |
| Who holds business logic? | The single program | Mostly the **client** | The **application server** |
| Client → DB direct SQL (ODBC/JDBC)? | Local access only | **Yes** — client invokes DB via query language/APIs | **No** — client calls the app server; app server calls DB |
| Shared by many users? | No meaningful sharing | Yes, central DB on server | Yes, central DB + pooled app servers |
| Scaling | One machine's limits | Grow the DB server; many fat clients to update | **Scale out app servers** (many in parallel) behind the frontend |
| Security | Whatever the machine offers | DB credentials reach every client; DB exposed to clients | Client **cannot directly access the DB** → more secure |
| Integrity | Program-local | Logic scattered/duplicated across clients | App server as **middle layer** reduces chances of data corruption |
| Maintenance | Trivial (one install) | Update every client on each change | Update the app server once; frontends stay thin |
| Typical fit | Personal/desktop, single-user, embedded use | Departmental client–server app | **WWW applications** (browser-based), large multi-user systems |

The lecture's three stated 3-tier advantages, mapped to the table: **scalability** (distributed application servers), **data integrity** (the app server middle layer minimises corruption chances — all writes pass one gatekeeper enforcing the rules), and **security** (no direct client→DB path). Add the honest costs an interviewer may probe: an extra network hop and more moving parts to deploy/debug — 3-tier buys control and scale with complexity, which is why the trivial cases still use 1-tier.

> ⚠️ **The classic confusion — "three tiers" ≠ "three schemas":** §4's three **schemas** are *levels of abstraction* (physical/logical/view) — a way of *describing* data. §8's three **tiers** are *logical components placed on machines* (frontend/app server/DB server) — a way of *deploying* an application. A 3-tier app still has a 3-schema database underneath it. Same number, unrelated ideas; naming the difference is a reliable interview differentiator.

## 9. Putting it together: the entry-point map

One breath, end to end: **raw data** (§1) is stored once as an interrelated **database**, managed by a **DBMS** (§2) whose seven mechanisms (§3) answer the seven file-system diseases. Users meet it through personalised **views** over one **logical schema** over hidden **physical storage** (§4); the schema is the stable design, instances are its changing contents, and physical changes shouldn't disturb programs (§5). Designs are expressed with **data models** (§6.1) and built/queried with **DDL/DML** (§6.2–6.3) from host programs via **ODBC/JDBC**, under a **DBA** (§7), deployed as 1-, 2- or 3-**tier** systems (§8). Every later note in this folder is one of those mechanisms gone deep — normalisation/FDs (`01-...`), transactions/ACID (`02-...`), concurrency (`03-...`), indexing/file organisation (`04-...`), ER/relational design (`05-...`), NoSQL/CAP (`06-...`), recovery/WAL (`07-...`), advanced SQL (`08-...`), and a full design case study (`09-...`).

---

## Interview Q&A

**Q1. What is data, and what is information? Give an example.**
Data is a collection of raw, unorganised facts (text, figures, observations) with no purpose or significance by itself, recorded and measured in bits/bytes. Information is data that has been processed, organised and given context so it enables decisions. Example: a pile of individual marks (`78, 35, 41, ...`) is data; "42 of 60 CS students scored below 40 in DBMS" — extracted by analysing and interpreting the marks — is information. Information depends on data; data does not depend on information.

**Q2. Quantitative vs qualitative data?**
Quantitative data is numerical and measurable/countable (weight, marks, cost) — arithmetic on it is meaningful. Qualitative data is descriptive but not numerical (name, gender, hair colour, an examiner's remark). The distinction is form, not importance.

**Q3. Define database and DBMS precisely. How do they differ?**
A database is an electronic system where data is stored so it can be easily accessed, managed and updated. A DBMS is the collection of interrelated data (the database, holding information relevant to an enterprise) **plus the set of programs to access those data** — performing insertion, retrieval, updating and deletion. Primary goal: store and retrieve database information conveniently and efficiently. So: database = the data; DBMS = data + managing software; neither is the application built on top.

**Q4. Why is a DBMS preferred over file-processing systems?**
File systems suffer seven problems, and each DBMS mechanism answers one: (1) redundancy and inconsistency → store each fact once centrally; (2) difficulty accessing data → ad-hoc query language, no new program per question; (3) data isolation in incompatible files → one integrated, shared database; (4) integrity problems (rules buried/duplicated in programs) → constraints declared in the schema and checked on every update; (5) atomicity problems (half-finished multi-file work after a crash) → transactions, all-or-nothing; (6) concurrent-access anomalies → DBMS concurrency control; (7) security problems (whole-file passwords) → fine-grained authorisation and views. Precision point: the DBMS *provides* these mechanisms; declaring constraints and configuring authorisation is still your job.

**Q5. In the file-system list, what does "data isolation" mean?**
Data scattered across separate files, each built for its own program, often in incompatible formats, so programs cannot easily share or combine it. It is *not* transaction isolation (ACID) — same word, different topic; confusing the two is a known trap.

**Q6. Explain the three-schema architecture. What is each level for?**
Three levels of abstraction hide storage detail so multiple users can access the same data, stored once, through personalised views. *Physical/internal* (lowest): how data is stored — low-level structures, storage allocation, compression/encryption; goal: algorithms for efficient access. *Logical/conceptual*: what data are stored and what relationships exist among them, hiding physical structure; goal: ease of use (the DBA decides what information to keep here). *View/external* (highest): a different view per user group — each view schema/subchema describes only that group's part and hides the rest, doubling as security. One physical and one logical schema, many view schemas.

**Q7. Instance vs schema? Give a tiny example.**
The instance is the collection of information stored at a particular moment; the schema is the overall design — a structural description of the data. The schema rarely changes; the data (instance) changes frequently. Like variable declarations with types in a program (schema) vs the values they hold over time (instance): adding a student, or updating Priya's department from CS to EC, changes the instance while `Student(student_id, name, dept)` stays put.

**Q8. What is data independence, and which kind did we study?**
Physical data independence: a change to the physical schema (storage structures, indexes, layout) should not affect the logical schema or application programs — e.g. adding a B-tree index on `Student(dept)` speeds up queries while every SQL statement stays identical. It is the payoff of the three-level architecture.

**Q9. What is a data model? Name examples.**
A collection of conceptual tools for describing data, data relationships, data semantics and consistency constraints — a way to describe the design at the logical level. Examples: the ER model (conceptual entities/relationships), the relational model (tables/tuples), the object-oriented model, and the object-relational model.

**Q10. DDL vs DML vs query language?**
DDL (Data Definition Language) specifies the database schema and consistency constraints, which must be checked every time the database is updated (`CREATE TABLE ... CHECK ...`). DML (Data Manipulation Language) expresses queries and updates: retrieval, insertion, deletion, updating. A query language is the part of DML that requests retrieval. In practice both live in one language — SQL (`CREATE`/`ALTER` are DDL; `SELECT`/`INSERT`/`UPDATE`/`DELETE` are DML) — written against the logical schema.

**Q11. How do application programs access the database? (ODBC/JDBC)**
Applications written in host languages (C/C++, Java) execute DML statements issued from the host program and receive results through a standard API/driver layer. ODBC (Open Database Connectivity, Microsoft-originated, classic C/C++ home) and JDBC (Java Database Connectivity, for Java) are the two named standards: program sends statement → DBMS executes against the logical schema → program reads back result rows. The program never touches data files directly.

**Q12. What are the functions of a DBA?**
The DBA has central control of the data and the programs accessing it: (1) schema definition; (2) storage structure and access methods; (3) schema and physical organisation modifications; (4) authorisation control; (5) routine maintenance — periodic backups, security patches and upgrades.

**Q13. Compare 1-tier, 2-tier and 3-tier architectures.**
1-tier: client, server and database all on one machine — simple, single-user, no sharing. 2-tier: client invokes DB functionality at the server through query-language statements using APIs like ODBC/JDBC — shared central DB, but business logic sits (duplicated) on clients and clients reach the DB directly. 3-tier: thin frontend client with no DB calls → application server (holds business logic) → DB server — best for WWW applications; advantages are scalability via distributed app servers, integrity (middle layer minimises corruption), and security (clients cannot directly access the DB), at the cost of an extra hop and complexity.

**Q14. Are "three tiers" and "three schemas" the same thing?**
No — the classic trap. Three *schemas* (physical/logical/view) are levels of abstraction for describing data. Three *tiers* (frontend/application server/database server) are logical components placed on machines for deployment. A 3-tier application still runs on a 3-schema database.

---

## Self-check (cover and recall)

- [ ] I can define data, quantitative vs qualitative data, and information — and give the marks-sheet → "42 of 60 below 40" example unprompted.
- [ ] I can recite the data-vs-information table, including "information depends on data; data does not depend on information".
- [ ] I can separate database / DBMS / database application in one sentence each.
- [ ] I can walk all 7 file-system problems through the university files, with the stepped scenario for redundancy, atomicity and concurrency.
- [ ] I can reproduce the problem→fix mapping table and state the precision caveat (mechanisms, not magic; redundancy reduced, not abolished).
- [ ] I can draw the three-level diagram, name each schema, goal and primary user — and explain "same data, many views, stored once".
- [ ] I can define instance vs schema, and redo the two-moments Student table showing the instance change while the schema stands still.
- [ ] I can explain physical data independence with the index-tuning example, and distinguish it from "the data never changes".
- [ ] I can define a data model (data, relationships, semantics, constraints) and name ER / relational / OO / object-relational.
- [ ] I can split DDL vs DML vs query language with one SQL example each, and place ODBC/JDBC in 3–4 lines.
- [ ] I can list the five DBA functions with a university instance each.
- [ ] I can compare 1-/2-/3-tier (logic location, direct DB access, scaling, security, fit) and explain why 3-tier/ schemas are different "threes".
