# 05. RelAlg, ER & Keys

> Based on LEC-3, LEC-4, LEC-7 and LEC-8 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf) and Part 14 of [DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf](./Resources/DBMS_Complete_Crash_Course-Shivansh-Vasu.pdf) (relational algebra — LEC-5/6 are image-only/absent in Full Notes)

> **Interview TL;DR:** Relational algebra is a small set of operations on tables (relations) — filter rows, pick columns, combine/stack/compare tables, join them — whose output is always another table, so operations nest and compose. SQL is superficially different syntax but rests on this algebra: `WHERE`=selection, `SELECT` columns=projection, `JOIN`=packed-up cartesian product + selection, `UNION`/`INTERSECT`/`EXCEPT`=the set operations. The ER model is the *drawing* you make before tables exist (entities, attributes, cardinalities, participation); the relational model is what you convert it into (tables, degree, cardinality of a table, domains); keys are the glue that make conversion and joins work. If you can compute one algebra expression by hand on a 5-row table and convert an M:N relationship into a junction table, you can answer most DBMS design interview questions. The ER half adds: strong vs weak entities, attribute kinds (composite, multi-valued, derived), cardinality vs participation, extended ER (specialisation/generalisation with attribute and participation inheritance, aggregation), and the mechanical ER→relational mapping rules (LEC-8) that turn that sketch into tables with keys and integrity constraints.

---

## 1. The 5-line refresher you need first

You probably know SQL already. This note assumes only the following (covered in the SQL folder), and everything else is built from scratch:

- A **table** stores rows about one kind of thing (`Student`, `Enrolled`).
- `SELECT ... FROM ... WHERE ...` reads data; `WHERE` filters rows, the column list picks columns.
- A **primary key (PK)** uniquely identifies a row; a **foreign key (FK)** in one table copies the PK of another to link them.
- `JOIN` stitches matching rows from two tables; `UNION` stacks equivalent query results.

Relational algebra (RA) is the *theory underneath that syntax*: a precise, table-in/table-out mini-language invented with the relational model (Codd, 1970). Interviewers ask about it for one reason — it forces you to say exactly what a query means, row by row, without hiding behind SQL keywords you memorised.

### 1.1 One running dataset for the whole note

Every operation below uses these same two tables (plus one tiny `Course` table for cartesian product and division). Learn to re-derive each result from these, and you can handle any variant an interviewer swaps in.

**Student**

| roll | name | dept | city |
|---|---|---|---|
| 101 | Rahul | CS | Delhi |
| 102 | Priya | CS | Mumbai |
| 103 | Arjun | EC | Delhi |
| 104 | Sneha | EC | Pune |
| 105 | Meera | ME | Jaipur |

**Enrolled** (who is taking which course; `999` is deliberately an orphan roll with no student, to expose join behaviour)

| roll | course |
|---|---|
| 101 | DBMS |
| 101 | OS |
| 102 | DBMS |
| 103 | OS |
| 104 | DBMS |
| 104 | OS |
| 104 | CN |
| 999 | DBMS |

**Course**

| course | credits |
|---|---|
| DBMS | 4 |
| OS | 4 |
| CN | 3 |

Two observations to carry through: Meera (`105`) is enrolled in nothing, and roll `999` is enrolled but is not a student. Almost every trap in this note is one of those two rows coming back to bite.

---

## 2. Relational model vocabulary (30 seconds, then move on)

An interviewer may ask *"define degree and cardinality"* expecting you to distinguish two completely different uses of words you already know from ER diagrams (Section 6). Keep them apart.

| Relational term | Means | In our Student table |
|---|---|---|
| Relation | Table (a **set** of tuples) | `Student` |
| Tuple | Row | `(103, Arjun, EC, Delhi)` |
| Attribute | Column | `roll`, `name`, `dept`, `city` |
| Domain | Set of allowed values for an attribute | `dept ∈ {CS, EC, ME, ...}`; `roll` = integers |
| Schema | Table name + attribute list, e.g. `Student(roll, name, dept, city)` | The *shape*, no rows |
| Instance | The actual rows at a moment in time | The 5 rows above |
| **Degree** | Number of **attributes** (columns) | 4 |
| **Cardinality** | Number of **tuples** (rows) *of that relation* | 5 |

> ⚠️ **Terminology trap:** In the *relational model*, "cardinality" = row count of a table. In *ER modelling*, "cardinality" = how many entities on one side can relate to one on the other (1:1, 1:N, M:N). Same word, different topic. Say which one you mean.

Properties of a pure relation (textbook ideal — SQL tables relax the first two, see §4.3):

- No duplicate tuples (it is a **set**).
- No inherent row or column order.
- Each cell holds **one atomic value** — no `"DBMS, OS"` stuffed in one cell (this is the seed of 1NF).
- Every value comes from its attribute's domain.
- Relation names are distinct across the database; attribute names are unique *within* a relation (the same name may recur in other relations — that recurrence is what makes joins and FKs possible).
- Order of rows and of columns carries no meaning, so two tables differing only in order are the same relation.

Integrity constraints that keep such tables consistent (entity, referential, domain, key constraints) are covered in §4.3.

---

## 3. Relational algebra: the operations

### 3.1 Intuition first

Think of a spreadsheet clerk. Allowed moves: *cross out rows that fail a test* (selection), *hide some columns* (projection), *tape two compatible sheets together / keep only ones on both / keep ones only on the first* (union, intersection, difference), *lay every sheet on top of every other* (cartesian product), and *glue matching rows side by side* (join = cartesian product done sensibly). Every move leaves you with a sheet of the same kind. That is the whole subject; the rest is notation.

Notation: `σ` sigma = selection (rows), `π` pi = projection (columns).

### 3.2 Selection — `σ_condition(R)`: filter rows, keep all columns

**Definition:** the subset of tuples of `R` for which the predicate is true. Degree unchanged; cardinality can only shrink or stay.

Step through by hand on `σ_{dept = 'CS'}(Student)`:

| roll | name | dept | city | Verdict |
|---|---|---|---|---|
| 101 | Rahul | CS | Delhi | ✅ keep |
| 102 | Priya | CS | Mumbai | ✅ keep |
| 103 | Arjun | EC | Delhi | ❌ dept is EC |
| 104 | Sneha | EC | Pune | ❌ |
| 105 | Meera | ME | Jaipur | ❌ |

Result (2 rows): Rahul, Priya.

Compound predicates work exactly as in SQL, with `∧` / `∨` / `¬` for AND/OR/NOT. `σ_{city='Delhi' ∧ dept='EC'}(Student)` → only Arjun (103). Note the predicate is evaluated **per tuple, using only that tuple's values** — no aggregates, no "compare to the average of the table" (that needs SQL extensions/grouping, not vanilla selection).

```sql
-- Algebra:  σ_{dept = 'CS'} (Student)
SELECT * FROM Student WHERE dept = 'CS';
```

### 3.3 Projection — `π_{attrs}(R)`: pick columns, rows may collapse

**Definition:** keep only the listed attributes. Because a relation is a set, **duplicate rows created by dropping columns are removed**.

`π_{name, city}(Student)` → 5 rows (every name is distinct, nothing collapses):

| name | city |
|---|---|
| Rahul | Delhi |
| Priya | Mumbai |
| Arjun | Delhi |
| Sneha | Pune |
| Meera | Jaipur |

But `π_{city}(Student)` → only **4** rows: Delhi appears once, though two students live there.

| city |
|---|
| Delhi |
| Mumbai |
| Pune |
| Jaipur |

```sql
-- Algebra:  π_{city} (Student)
SELECT DISTINCT city FROM Student;   -- DISTINCT is doing real work here; see trap below
```

> ⚠️ **Common interview trap — "projection = SELECT columns":** In pure RA, projection *always* deduplicates (set semantics). In SQL, `SELECT city FROM Student` returns 5 rows with Delhi twice, because SQL tables are **bags (multisets)** by default; you need `SELECT DISTINCT` to mimic RA. The same gap applies to `UNION` (dedupes) vs `UNION ALL` (does not). Interviews reward naming this: *"RA is set-based; SQL is bag-based unless DISTINCT/set-ops or a PK/unique constraint restore set behaviour."* In practice a `PRIMARY KEY` on the projected attributes also eliminates duplicates — but that is a constraint effect, not SQL default behaviour.

### 3.4 Set operations — `∪`, `∩`, `−`: stack, overlap, subtract

**Definition:** union = tuples in either; intersection = tuples in both; difference = tuples in the first but **not** the second (`R − S` is directional!).

**Compatibility rule (frequently asked):** `R ∪ S`, `R ∩ S`, `R − S` require the two relations to be **union-compatible**: same degree, and corresponding attributes drawn from the same domains. `(roll, name)` unions with `(roll, name)`, never with `(roll, course)`.

Build two compatible relations by projecting to one column:

- `CSRolls = π_{roll}(σ_{dept='CS'}(Student))` = {101, 102}
- `ECRolls = π_{roll}(σ_{dept='EC'}(Student))` = {103, 104}
- `DelhiRolls = π_{roll}(σ_{city='Delhi'}(Student))` = {101, 103}

| Operation | Expression | Result | Reading |
|---|---|---|---|
| Union | `CSRolls ∪ ECRolls` | 101, 102, 103, 104 | every CS *or* EC student |
| Intersection | `DelhiRolls ∩ ECRolls` | 103 | in *both* — only Arjun |
| Difference | `ECRolls − DelhiRolls` | 104 | EC but *not* Delhi — only Sneha |
| Difference (reversed!) | `DelhiRolls − ECRolls` | 101 | direction matters: only Rahul |

```sql
-- Algebra:  CSRolls ∪ ECRolls
SELECT roll FROM Student WHERE dept = 'CS'
UNION
SELECT roll FROM Student WHERE dept = 'EC';

-- Algebra:  DelhiRolls ∩ ECRolls
SELECT roll FROM Student WHERE city = 'Delhi'
INTERSECT
SELECT roll FROM Student WHERE dept = 'EC';

-- Algebra:  ECRolls − DelhiRolls
SELECT roll FROM Student WHERE dept = 'EC'
EXCEPT
SELECT roll FROM Student WHERE city = 'Delhi';
```

Dialect note: `INTERSECT` / `EXCEPT` are native in PostgreSQL; MySQL only gained them in 8.0.31, so on older MySQL you emulate them with `IN` / `NOT IN` / anti-joins. `UNION` exists everywhere but remember it dedupes, unlike `UNION ALL`. Edge case worth one sentence in an interview: `NULL`s in set operations are treated as "equal for grouping purposes" by most engines, which surprises people — another reason real schemas lean on `NOT NULL` keys.

### 3.5 Cartesian product — `R × S`: every row with every row

**Definition:** concatenate every tuple of `R` with every tuple of `S`. Degree adds (`deg R + deg S`); cardinality **multiplies** (`|R| × |S|`). It looks useless alone — its job is to be the raw material folds are built from: join is cartesian product + selection (§3.7).

`π_{roll,name}(Student) × Course` → 5 × 3 = **15 rows**. All of them:

| roll | name | course | credits |
|---|---|---|---|
| 101 | Rahul | DBMS | 4 |
| 101 | Rahul | OS | 4 |
| 101 | Rahul | CN | 3 |
| 102 | Priya | DBMS | 4 |
| 102 | Priya | OS | 4 |
| 102 | Priya | CN | 3 |
| 103 | Arjun | DBMS | 4 |
| 103 | Arjun | OS | 4 |
| 103 | Arjun | CN | 3 |
| 104 | Sneha | DBMS | 4 |
| 104 | Sneha | OS | 4 |
| 104 | Sneha | CN | 3 |
| 105 | Meera | DBMS | 4 |
| 105 | Meera | OS | 4 |
| 105 | Meera | CN | 3 |

Read it as *"for each student, list each course"* — including nonsense pairings (Meera taking DBMS). That nonsense is exactly what a selection/join condition then removes.

```sql
-- Algebra:  π_{roll,name}(Student) × Course
SELECT s.roll, s.name, c.course, c.credits
FROM Student s CROSS JOIN Course c;
-- MySQL/PostgreSQL also allow:  FROM Student s, Course c  (implicit cartesian product — avoid in readable code, it usually hides a forgotten JOIN condition)
```

> ⚠️ **Mistake students make:** forgetting the `ON` condition in SQL (`FROM A, B` with no join predicate) silently produces this product. On a 10⁶ × 10³ join that is a billion-row intermediate — the classic "my query hung" bug. In RA terms: a join missing its condition degenerates to `×`.

### 3.6 Rename — `ρ`: give a (copy of a) relation a new name

**Definition:** `ρ_{newName}(R)` renames the relation; `ρ_{new(attrs)}(R)` also renames attributes. Needed when the same relation must appear twice in one expression (self-join), because two relations in an expression need distinguishable attribute names.

*"Pairs of different students from the same city"* — `Student` must be used twice, so rename the copies `A` and `B` and select where cities match and rolls differ:

```text
π_{A.roll, B.roll} ( σ_{A.city = B.city ∧ A.roll ≠ B.roll} ( ρ_A(Student) × ρ_B(Student) ) )
```

Result (ordered pairs — (a,b) and (b,a) are different rows in a product):

| A.roll | B.roll |
|---|---|
| 101 | 103 |
| 103 | 101 |

Only Delhi has two students, hence exactly these two rows. (If you want unordered pairs, add `A.roll < B.roll` — a theta condition — giving just `(101, 103)`.)

```sql
-- Algebra: ρ_A(Student) ⋈ ρ_B(Student) on same city, different roll
SELECT a.roll AS a_roll, b.roll AS b_roll
FROM Student a JOIN Student b
  ON a.city = b.city AND a.roll <> b.roll;
```

Without rename, `Student.city` is ambiguous — which copy? Rename is SQL's table alias/`AS`. Source notes often gloss rename as "just aliasing"; the deeper point is that it is what makes self-joins *expressible at all*.

### 3.7 Joins — cartesian product + selection, in three flavours

**General (theta) join:** `R ⋈_θ S = σ_θ(R × S)` for *any* predicate θ comparing attributes (equality, `≠`, `<`, ...). Three named subspecies:

| Join | Condition | SQL flavour |
|---|---|---|
| **Theta join** | arbitrary θ, e.g. `A.roll ≠ B.roll`, `credits ≥ 4` | `JOIN ... ON <any predicate>` |
| **Equi join** | θ uses only `=` between attributes | the everyday `JOIN ... ON a.x = b.x` |
| **Natural join** | equate **all attributes with the same name** in both relations; common attribute appears **once** in the result | `NATURAL JOIN` (best avoided in readable SQL — see trap) |

**Equi / natural join on our data.** `Student` and `Enrolled` share exactly one attribute name, `roll`, so natural join = equi join on roll, with `roll` shown once. Match each enrollment to its student:

| roll | name | dept | city | course |
|---|---|---|---|---|
| 101 | Rahul | CS | Delhi | DBMS |
| 101 | Rahul | CS | Delhi | OS |
| 102 | Priya | CS | Mumbai | DBMS |
| 103 | Arjun | EC | Delhi | OS |
| 104 | Sneha | EC | Pune | DBMS |
| 104 | Sneha | EC | Pune | OS |
| 104 | Sneha | EC | Pune | CN |

7 rows: enrollment `999 DBMS` dropped (no matching student), Meera (`105`) absent (no enrollments). That is inner-join behaviour — RA joins have no `NULL`-padding; SQL's `LEFT JOIN` and friends are pragmatic *extensions* beyond basic RA.

```sql
-- Algebra:  Student ⋈ Enrolled          (natural join)
SELECT s.roll, s.name, s.dept, s.city, e.course
FROM Student s JOIN Enrolled e ON s.roll = e.roll;   -- safer explicit equi-join

-- Theta example (inequality θ): CS students paired with DBMS-enrollments of a *different* roll.
-- Algebra:  (σ_{dept='CS'} Student) ⋈_{S.roll ≠ E.roll} (σ_{course='DBMS'} Enrolled)
SELECT s.roll AS student_roll, e.roll AS enrolled_roll, e.course
FROM Student s JOIN Enrolled e
  ON s.dept = 'CS' AND e.course = 'DBMS' AND s.roll <> e.roll;
-- Rows: (101,102), (101,104), (101,999), (102,101), (102,104), (102,999)  → 6 rows
```

> ⚠️ **Common interview trap — natural join bites silently.** Natural join matches on *every* same-named attribute, not the one you intended. If `Enrolled` later gained a copied `name` column, the join would silently *also* require names to match (and drop rows where a name was corrected in one table but not the other). Worse: if two tables share **no** attribute names, natural join degenerates into a cartesian product. And if a column is added to both tables tomorrow (say `city` lands in `Enrolled` for convenience), yesterday's correct query changes meaning with no error. This is why readable SQL almost never uses `NATURAL JOIN`: an explicit `ON` states intent and is immune to schema additions. If an interviewer asks *"natural vs equi join?"*, answer: same result here, but natural additionally (a) auto-discovers the condition from names and (b) emits the common column once — and that (a) is a liability, not a feature.

### 3.8 Division — `÷` (not in the source PDF; a favourite follow-up)

**Question division answers:** *"who did **all** of these?"* — a universal quantification ("for every required course, there exists an enrollment") that `JOIN`/`GROUP BY` fumble. It is **derived, not primitive**: division can be built from projection, cartesian product, difference and projection again, which is precisely why textbooks omit it from the core set yet interviewers love it.

Setup: `RequiredCourses = {DBMS, OS}` (say, the compulsory pair). Compute `Enrolled ÷ RequiredCourses`, i.e. rolls having **both** a DBMS row and an OS row in `Enrolled`. Check each candidate roll for a *missing* required course:

| roll | DBMS? | OS? | Verdict |
|---|---|---|---|
| 101 | ✅ | ✅ | **include** |
| 102 | ✅ | ❌ | exclude (missing OS) |
| 103 | ❌ | ✅ | exclude (missing DBMS) |
| 104 | ✅ | ✅ | **include** |
| 999 | ✅ | ❌ | exclude (missing OS) |

Result: `{101, 104}`. (Change the requirement to all three courses `{DBMS, OS, CN}` and only Sneha, 104, survives — a good "what if the divisor grows?" probe.)

```sql
-- "Students who took ALL required courses": for each required course, NOT missing an enrollment.
SELECT DISTINCT e.roll
FROM Enrolled e
WHERE NOT EXISTS (
    SELECT 1 FROM RequiredCourses r
    WHERE NOT EXISTS (
        SELECT 1 FROM Enrolled e2
        WHERE e2.roll = e.roll AND e2.course = r.course
    )
);
-- Result: 101, 104
```

The alternative `GROUP BY roll HAVING COUNT(DISTINCT course) = (SELECT COUNT(*) FROM RequiredCourses)` works only if `Enrolled.course` can't contain required-looking junk values (extra non-required courses don't break the count of *distinct required-matching* rows only if you join/filter first) — the double `NOT EXISTS` states the universal directly and is robust. Edge cases: an empty divisor is degenerate (vacuously, every roll qualifies; RA conventions differ here — say so rather than bluffing), and `NOT IN`-based versions break if `course` can be `NULL`.

### 3.9 Closure — why algebra composes (and why σ + π are powerful)

**Closure property:** *every* operator takes relations and returns a relation. Therefore any expression's output can feed another operator: `π_{name}(σ_{dept='CS' ∧ city='Delhi'}(Student))` = "names of CS students in Delhi" → `Rahul`. There is no special "final answer" type; intermediate results are tables, exactly like nested subqueries/CTEs in SQL (a `WITH` clause is closure with names).

```text
        Student
           │  σ_{dept='CS' ∧ city='Delhi'}
           ▼
     ┌─────────────┐
     │ 101 Rahul … │        (one-row relation)
     └─────────────┘
           │  π_{name}
           ▼
     ┌─────────┐
     │  Rahul  │            (one-column relation)
     └─────────┘
```

Why are selection and projection — seemingly trivial — called powerful?

1. **They are the query optimiser's atoms.** Pushing a `σ` below a join (filter early, join fewer rows) and pushing a `π` down (fetch only needed columns) are the two most valuable rewrites; both are pure RA identities, and textbook optimisers (and internally, real ones) are built on them.
2. **With cartesian product they generate everything else.** Join = `σ` over `×`; intersection can be built from product/difference/projection tricks. The complete primitive core is `{σ, π, ∪, −, ×}` — everything else in this note (∩, ⋈, ÷, rename in some formulations) is syntactic sugar over these five. *That* is the precise sense in which the algebra is small but complete (Codd's theorem: RA has the same expressive power as the (relational) calculus — "what" vs "how" descriptions of the same queries).
3. **SQL's written order hides this.** You write `SELECT ... FROM ... WHERE ...` but execution is `FROM/JOIN → WHERE → SELECT` — the algebra's inside-out nesting is the honest picture of how the data actually flows.

> ⚠️ **Correction to the source PDF:** it calls RA simply "the theoretical foundation of SQL" and natural join "INNER JOIN on common attributes". Both are usable one-liners but hide the examinable nuance: (i) SQL defaults to **bags**, RA to **sets** (§3.3); (ii) RA joins cannot produce `NULL`-padded outer-join rows — SQL `LEFT JOIN` is an extension; (iii) a missing join condition is not "no join", it is a cartesian product.

### 3.10 Summary table — algebra ⇄ SQL

| Algebra | Op | SQL equivalent | Watch out for |
|---|---|---|---|
| `σ_c(R)` | selection | `WHERE c` | per-row predicates only; no aggregates |
| `π_{a}(R)` | projection | `SELECT a ...` + `DISTINCT` | SQL keeps duplicates without `DISTINCT` |
| `R ∪ S` | union | `UNION` | dedupes; `UNION ALL` ≠ RA |
| `R ∩ S` | intersection | `INTERSECT` | MySQL < 8.0.31 lacks it |
| `R − S` | difference | `EXCEPT` | direction matters |
| `R × S` | cartesian | `CROSS JOIN` / `FROM R, S` | cardinality multiplies |
| `ρ(R)` | rename | table alias `AS` | enables self-joins |
| `R ⋈_θ S` | theta join | `JOIN ... ON θ` | θ may be any predicate |
| `R ⋈ S` | natural join | `NATURAL JOIN` | brittle: matches *all* same-named attrs |
| `R ÷ S` | division | double `NOT EXISTS` | "for **all**" queries; derived op |

---

## 4. Keys — the glue (taxonomy + how to *find* candidate keys)

### 4.1 Taxonomy, precisely

| Key | Definition | Example in our schema |
|---|---|---|
| **Super key** | Any attribute set that uniquely identifies a tuple (redundancy allowed) | `{roll}`, `{roll, name}`, `{email}`… every superset of a candidate key is a super key |
| **Candidate key** | A **minimal** super key: removing any attribute destroys uniqueness | `{roll}` and `{email}` if emails are unique |
| **Primary key** | The *chosen* candidate key; `UNIQUE + NOT NULL`, one per table | `Student.roll` |
| **Alternate key** | A candidate key not chosen as PK | `Student.email` (enforce with `UNIQUE`) |
| **Foreign key** | Attribute(s) referencing a PK/unique key elsewhere; each value must match or be `NULL` (referential integrity) | `Enrolled.roll → Student.roll` (our orphan `999` would be *rejected* by this FK — which is the point) |
| **Composite key** | A key made of ≥2 attributes | PK of `Enrolled` = `(roll, course)` |
| **Compound key** | A composite key whose parts are themselves FKs (terminology used in LEC-7; many texts use the two words loosely) | Junction PK `(student_id, course_id)` — two FKs |
| **Surrogate key** | Artificial generated identifier with no business meaning | `AUTO_INCREMENT` / `SERIAL` / `GENERATED ... AS IDENTITY` PK |

Choosing a PK: prefer candidate keys that are **stable** (won't change), **short**, **non-null** and **never reused**. That is why a generated `student_id` often beats `email` (people change emails) even when email is currently unique — and you then still enforce email uniqueness separately.

```sql
CREATE TABLE Student (
    roll  INT PRIMARY KEY,                 -- chosen candidate key (often a surrogate-generated id instead)
    name  VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,    -- alternate key, still enforced
    dept  VARCHAR(10)  NOT NULL,
    city  VARCHAR(50)
);

CREATE TABLE Enrolled (
    roll   INT NOT NULL,
    course VARCHAR(20) NOT NULL,
    PRIMARY KEY (roll, course),            -- composite candidate key: neither attribute alone is unique
    FOREIGN KEY (roll) REFERENCES Student(roll)   -- 999 DBMS would now fail to insert
);
```

### 4.2 Procedure: find candidate keys from functional dependencies

Given FDs (X → Y means "X determines Y"), attribute closure `X⁺` = everything reachable from X. A set K is a candidate key iff `K⁺` = all attributes **and** no proper subset of K also does that.

1. **Seed:** every attribute that never appears on the right-hand side of any FD must be in *every* candidate key — start with it.
2. **Grow:** take the seed (plus, if needed, attributes appearing only rarely on RHS) and compute its closure with the FDs.
3. **Test minimality:** if closure = all attributes, try dropping one attribute at a time; if closure still covers everything without it, it was redundant.
4. **Repeat** for any other minimal sets found.

Worked example — `StudentInfo(roll, email, name, dept)` with FDs `roll → email, name, dept` and `email → roll, name, dept`:

- `{roll}⁺ = {roll, email, name, dept}` (all attributes) → super key; single attribute, so minimal → **candidate key**.
- `{email}⁺ = {email, roll, name, dept}` (via `email → roll`, then `roll → …`) → **candidate key**.
- `{roll, email}⁺` is also everything, but drop `email` and it still works → super key, *not* candidate.

Applied to `Enrolled(roll, course)` with no non-trivial FDs: `{roll}⁺ = {roll}`, `{course}⁺ = {course}`, but `{roll, course}⁺` = everything and neither part removable → the composite pair is the unique candidate key. That is exactly why M:N junction tables get composite PKs (§5.4).

> ⚠️ **Mistake students make:** listing "email" as *the* candidate key because values look unique in today's 5 rows. Uniqueness in the *data* is not a candidate key; uniqueness forced by the *rules* (FDs/constraints) is. If nothing forbids two students sharing an email, `email` is not a key however clean the sample looks.

### 4.3 Integrity constraints — what the DBMS refuses to store (LEC-7)

A **data model** is a set of concepts for describing data, relationships, semantics *and consistency constraints* — so constraints are part of the design, not an afterthought bolted onto tables. Every CRUD operation must preserve them; that is what "the database stays consistent" means mechanically.

| Constraint family | Rule | SQL mechanism | College example |
|---|---|---|---|
| **Entity integrity** | Every relation has a PK; no PK attribute may be `NULL` (a candidate-key value that identifies a tuple cannot be missing) | `PRIMARY KEY` (= `UNIQUE` + `NOT NULL`) | `Student.roll` can never be `NULL` or duplicated |
| **Referential integrity** | Every FK value is either `NULL` or matches a PK/unique-key value in the referenced (parent) table; the FK-holding table is the referencing (child) table | `FOREIGN KEY ... REFERENCES` | `Enrolled.roll = 999` is rejected because no such `Student` exists |
| **Domain integrity** | Every value lies in its attribute's domain (type + allowed range/set) | column types, `CHECK`, `ENUM`/lookup table | `credits > 0`; a birth-year/marks column bounded by `CHECK (marks BETWEEN 0 AND 100)` |
| **Key constraints** | Key attributes are unique (and PK attributes not null) | `PRIMARY KEY`, `UNIQUE` | `Student.email` unique as an alternate key |

> ⚠️ **Correction to a common oversimplification:** lists that call `NOT NULL`, `UNIQUE`, `DEFAULT`, `CHECK`, `PRIMARY KEY`, `FOREIGN KEY` "the six key constraints" conflate categories. `NOT NULL`/`UNIQUE`/`DEFAULT`/`CHECK` are *column* constraints; `PRIMARY KEY`/`FOREIGN KEY` are *table/key* constraints built from them. The examinable families are the four rows above. Two SQL quirks to name if asked: a plain `UNIQUE` column in SQL usually *allows* `NULL`s (often several), unlike a PK; and `DEFAULT` merely supplies a value when none is given — it enforces nothing about consistency.

---

## 5. ER model — drawing the database before building it

### 5.1 Intuition

Relational model = the building. ER model = the architect's sketch: boxes for things you store facts about, diamonds for how they connect, and notes on each thing's details. You sketch this first (with stakeholders, in their vocabulary), *then* translate mechanically into tables. An interviewer who shows you a requirements paragraph is really asking: can you draw this, then convert it?

### 5.2 Entities: strong vs weak

| Type | Exists independently? | Identified by | College example |
|---|---|---|---|
| **Strong entity** | Yes | its own PK | `Student`, `Course`, `Department`, `Teacher` |
| **Weak entity** | No — meaningless without its owner | partial key (discriminator) **+ owner's PK** | `ExamPaper`: `exam_no` repeats across courses; `(course_id, exam_no)` identifies it. Deleting the course deletes its papers. |

```text
            ┌──────────┐        identifies        ╔═══════════╗
            │  Course  │ ════════════════════════ ║ ExamPaper ║
            └──────────┘   (double line = total)   ╚═══════════╝
             strong box                            double box = weak entity
```

### 5.3 Attributes

| Kind | Meaning | College example | Relational fate (§5.4) |
|---|---|---|---|
| Simple | indivisible | `age`… (prefer stored `dob`) | one column |
| Composite | splits into parts | `name → (first_name, last_name)`, `address → (street, city, pin)` | flatten to sub-columns (or very rarely a sub-table) |
| Single-valued | one value per entity | `dob` | one column |
| **Multi-valued** | many values per entity | student's `phone_numbers` | **own table**, one row per value — never `"98…, 97…"` in a cell |
| **Derived** | computable from others | `age` from `dob` | don't store; compute (or store only for performance, with a maintenance story) |
| Key | identifies the entity | `student_id` | PK |

### 5.4 Cardinality & participation — and the conversion, step by step

**Cardinality** (ER sense): how many of B can relate to one A, and vice versa — 1:1, 1:N, M:N. **Participation**: whether *every* instance must take part (total, double line) or *may* (partial, single line).

```text
                       ┌────────────┐
                       │ Department │
                       └────────────┘
                             │ 1
                             │      (every Student in exactly one Department: total on Student side)
   ════════════════════════  N
   (double line = total)     │
                       ┌────────────┐        M        ┌──────────┐       N        ┌────────┐
                       │  Student   │ ───── Enrolls ──────── │  Course  │ ───── owns ──── │ Teacher│
                       └────────────┘        (M:N)      └──────────┘   (1:N: one      └────────┘
                        partial: a student                partial: a course          teacher, many
                        may not be enrolled yet           may have no enrollments    courses)
```

Reading rules that prevent the classic errors:

- In `(min, max)` / crow's-foot notation, constraints are written **at the far side** ("look across"): Student side reads `0..N` (may be unenrolled), Department side reads `1..1` from a student's viewpoint. In older Chen diagrams the `1`/`N` labels sit *near* their entity — same facts, opposite label placement. State your notation; most disagreements are notation, not modelling.
- "Every employee must work in a department" (total participation) becomes `NOT NULL` on the FK; "may manage" (partial) leaves it nullable or optional in the child table.

**Conversion rules (ER ⇒ relational), applied to the college diagram:**

1. **Strong entity → table**, simple attributes → columns, composite → flattened sub-columns, key attribute → PK, derived → omitted.
2. **1:N → FK on the N side.** `Department 1:N Student` → `Student.dept_id` FK, `NOT NULL` iff Student's participation is total. `Teacher 1:N Course` → `Course.teacher_id` FK.
3. **M:N → junction table** whose PK is the composite of both FKs; relationship attributes live there. This is the step interviewers probe hardest.
4. **Multi-valued attribute → separate table** (PK = owner PK + value).
5. **Weak entity → table** with PK = (owner PK, partial key), owner PK also an FK.
6. **1:1** → FK on either side (prefer the total-participation side; or merge tables if both total and always together).

Resulting schema:

```sql
CREATE TABLE Department (
    dept_id   INT PRIMARY KEY,
    dept_name VARCHAR(100) NOT NULL
);

CREATE TABLE Student (
    student_id INT PRIMARY KEY,
    first_name VARCHAR(50) NOT NULL,     -- composite `name`, flattened
    last_name  VARCHAR(50),
    email      VARCHAR(100) UNIQUE NOT NULL,
    dob        DATE NOT NULL,            -- age is DERIVED from dob: not stored
    dept_id    INT NOT NULL,             -- total participation → NOT NULL
    FOREIGN KEY (dept_id) REFERENCES Department(dept_id)
);

CREATE TABLE StudentPhone (              -- multi-valued attribute → own table
    student_id INT NOT NULL,
    phone      VARCHAR(15) NOT NULL,
    PRIMARY KEY (student_id, phone),
    FOREIGN KEY (student_id) REFERENCES Student(student_id) ON DELETE CASCADE
);

CREATE TABLE Teacher (
    teacher_id INT PRIMARY KEY,
    teacher_name VARCHAR(100) NOT NULL
);

CREATE TABLE Course (
    course_id  INT PRIMARY KEY,
    course_name VARCHAR(100) NOT NULL,
    credits    INT NOT NULL CHECK (credits > 0),
    teacher_id INT,                      -- 1:N FK on the N side; nullable = partial participation
    FOREIGN KEY (teacher_id) REFERENCES Teacher(teacher_id)
);

CREATE TABLE Enrolls (                   -- M:N resolved via junction table
    student_id INT NOT NULL,
    course_id  INT NOT NULL,
    enrolled_on DATE NOT NULL DEFAULT CURRENT_DATE,   -- relationship attributes live here
    grade      CHAR(2),
    PRIMARY KEY (student_id, course_id),              -- composite candidate key (§4.2)
    FOREIGN KEY (student_id) REFERENCES Student(student_id),
    FOREIGN KEY (course_id)  REFERENCES Course(course_id)
);

CREATE TABLE ExamPaper (                 -- weak entity: exists only inside a Course
    course_id INT NOT NULL,
    exam_no   INT NOT NULL,              -- partial key: only unique within its course
    exam_date DATE,
    PRIMARY KEY (course_id, exam_no),
    FOREIGN KEY (course_id) REFERENCES Course(course_id) ON DELETE CASCADE
);
```

Notice how this *is* our running example, grown up: `Enrolls` here is `Enrolled` from §1.1 with its composite PK and FK made explicit — which is why roll `999` can no longer exist.

> ⚠️ **Common interview trap — "just put the FK on both sides" for M:N.** A student row can hold only one `course_id` per row without violating atomicity; a second FK column (`course2_id`, …) caps enrolments arbitrarily and breaks querying ("who takes DBMS?" searches N columns). The junction table is not a style preference, it is forced by 1NF + set semantics. Follow-up the interviewer will ask: *where do `grade`/`enrolled_on` go?* — on the junction table, because they describe the *pairing*, not either entity alone.

> ⚠️ **Second trap — placement by habit.** `Student.dept_id` (FK on N side) is correct because many students share one department; putting `dept_id` plus a `student_id` column in `Department` would allow a department row to name only one student. Mnemonic: *the FK lives with the "many"*.

Extended ER (one line each, rarely more than a definition is asked): **generalisation** = bottom-up (Car/Truck/Bike → Vehicle); **specialisation** = top-down (Employee → Manager/Engineer); **aggregation** = treat a relationship as an entity (the Student–Course *enrolment* itself being managed/certified). Generalisation/specialisation map to tables several valid ways (one table with a type column, table-per-subclass, etc.) — if asked, name the trade-off (query simplicity vs. nulls/constraint enforcement) rather than one "correct" mapping.

---

## 6. How an interviewer probes deeper (follow-up chains)

Expect a ladder, not isolated definitions. Rehearse climbing it:

1. *"Write σ/π for …"* → compute on the tiny table → *"now in SQL"* → *"what if there are duplicates?"* (set vs bag) → *"how would the optimiser use that?"* (pushdown, §3.9).
2. *"Natural join vs JOIN ON?"* → §3.7 trap → *"what breaks if a column is added?"* → *"rewrite without natural join"*.
3. *"Students who took all courses?"* → division → *"write it in SQL"* (double `NOT EXISTS`) → *"what if a required course is added?"* (divisor table, no query change — that's the point).
4. *"Design a college database"* → ER sketch → *"convert M:N"* → *"where does grade go?"* → *"student has two phone numbers?"* (multi-valued table) → *"delete a course — what happens to its exam papers?"* (weak entity + `ON DELETE CASCADE`, or restrict).
5. *"Find candidate keys"* → closure procedure §4.2 → *"which would you pick as PK and why?"* (stability, nullability, width, surrogate trade-off).

---

## Interview Q&A

**Q1. What is relational algebra, and how does it relate to SQL?**
RA is a formal query language on relations with a handful of composable operations (selection, projection, set ops, product, rename, joins, division); every expression evaluates to a relation. SQL implements the same ideas with different syntax — `WHERE` is selection, column lists are projection, `JOIN` packages product+selection — while adding bags, ordering and aggregates. Mentioning closure ("outputs are relations, so expressions nest") is the line that separates memorised answers from understood ones.

**Q2. Selection vs projection — one line each, with SQL?**
Selection `σ_c(R)` filters rows by a per-tuple predicate and keeps all columns (`WHERE`). Projection `π_{attrs}(R)` keeps chosen columns and, in RA's set semantics, removes duplicates created by dropping columns (`SELECT DISTINCT cols` in SQL). Degrees: selection preserves degree, projection reduces it to the attribute count.

**Q3. Why is projection in SQL not just `SELECT`?**
Because SQL tables are bags: `SELECT city FROM Student` returns Delhi twice, RA's `π_city` returns it once. You need `DISTINCT` (or a PK/unique constraint on the projected columns, or a set operation) to reproduce RA. Conversely `UNION ALL` has no RA equivalent at all. This set-vs-bag distinction is the single most-rewarded nuance in this topic.

**Q4. Natural join vs equi join? When is natural join dangerous?**
An equi join equates specified attributes with `=`; a natural join auto-equates *all* same-named attributes and emits each common column once. They coincide on our Student⋈Enrolled (only `roll` is shared), but natural join silently changes meaning when a same-named column is added to either table, and degenerates to a cartesian product if none are shared. Readable SQL spells out `JOIN ... ON` explicitly.

**Q5. What is a cartesian product, and why does it matter if nobody writes it?**
`R × S` pairs every tuple of R with every tuple of S (degree adds, cardinality multiplies — 5×3=15 in our example). It matters because join is defined as selection over a product, the optimiser reasons in those terms, and forgetting a join condition in SQL (`FROM A, B`) silently produces a product — usually the cause of a "hung" query.

**Q6. Find students who took *all* required courses. How?**
That's relational division: `Enrolled ÷ RequiredCourses`. In SQL, use double `NOT EXISTS` — a student qualifies iff there is no required course for which no matching enrollment exists. On our data with required = {DBMS, OS} the answer is rolls 101 and 104. The divisor-as-table version needs no query change when requirements grow.

**Q7. Degree vs cardinality — and the ER meaning of cardinality?**
In the relational model, degree = number of attributes (columns) and cardinality = number of tuples (rows) of a relation. In ER modelling, cardinality constrains how many instances on one side may relate to instances on the other (1:1, 1:N, M:N), and participation (total/partial) says whether participation is mandatory or optional. Same word, different jobs — state which you mean.

**Q8. Convert this ER design to tables: Student M:N Course.**
Strong entities become tables; the 1:N Department link becomes `Student.dept_id` FK; the M:N becomes a junction table `Enrolls(student_id, course_id, enrolled_on, grade)` with composite PK `(student_id, course_id)` and both FKs, holding relationship attributes like grade. Multi-valued attributes (phones) get their own table; derived attributes (age) are computed, not stored; weak entities (ExamPaper) take owner PK + partial key as PK.

---

## Self-check (cover and recall)

- [ ] I can state degree, cardinality, domain, schema vs instance — and flag the ER meaning of cardinality.
- [ ] Given the §1.1 tables, I can compute `σ`, `π` (including deduplication), `∪`, `∩`, `−` (both directions) by hand.
- [ ] I can explain join = `σ` over `×`, and distinguish theta / equi / natural joins with a worked result each.
- [ ] I can explain the natural-join trap (extra same-named column; no common column ⇒ cartesian product).
- [ ] I can do the self-join-for-same-city query and say why rename/aliases are indispensable.
- [ ] I can solve "took ALL required courses" with division in algebra and double `NOT EXISTS` in SQL.
- [ ] I can state the closure property, give a nested example, and name the primitive core `{σ, π, ∪, −, ×}`.
- [ ] I can recite the key taxonomy and run the closure procedure to find candidate keys on a small FD set.
- [ ] I can draw the college ER sketch (strong/weak entities, attribute kinds, cardinality + participation) and convert it table-by-table, especially M:N → junction table.
- [ ] I can answer, in one breath each: set vs bag semantics, why an FK goes on the N side, and where relationship attributes live.
