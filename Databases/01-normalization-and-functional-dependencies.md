# 01. Normalization & Functional Dependencies

> Based on LEC-11 of [DBMS_Full_Notes.pdf](./Resources/DBMS_Full_Notes.pdf), with keys from LEC-7 of the same notes

> **Interview TL;DR:** Normalization splits one fat table into smaller tables so each fact is stored **once**, removing insert/update/delete anomalies.
> You test a schema with **functional dependencies** (`X → Y`: same `X` ⇒ same `Y`).
> 1NF = atomic values, 2NF = no partial dependency on part of a candidate key, 3NF = no transitive dependency (with one prime-attribute exception),
> BCNF = every determinant is a superkey, 4NF = no non-trivial multivalued dependency.
> 3NF synthesis is always lossless + dependency-preserving; BCNF decomposition is always lossless but may lose dependency preservation.

---

## 1. Why Normalize: One Running Example

### The intuition first

Imagine a spreadsheet where the admin types *everything* about a student enrolment on one row: the student, their department, the course, the instructor. Every fact about the department is re-typed on every row of every student in it. The moment a fact changes, it must be changed in dozens of places — miss one and the database now believes two contradictory things. Normalization is the discipline of storing each fact in exactly one place and *joining* when you need the full picture.

The same failure appears in any generic system — e.g. a library loan table that copies `book_title` into every loan row: retitling a book becomes a risky mass `UPDATE` instead of a one-row edit in a `Book` table.

### The raw (pre-normalization) table

```text
student_id | student_name | dept_id | dept_name | courses_taken | instructor_ids
-----------+--------------+---------+-----------+---------------+------------------
101        | Rahul        | 10      | CS        | DBMS, OS      | 201, 202
102        | Priya        | 10      | CS        | DBMS          | 201
103        | Arjun        | 20      | ECE       | CN            | 203
```

Three problems are visible before any theory:

| Problem | Where | What goes wrong |
|---|---|---|
| Multi-valued cell | `courses_taken = 'DBMS, OS'` | You cannot `WHERE course = 'DBMS'`, join on course, or enforce a FK. |
| Repeated facts | `dept_name` repeats for every CS student | Rename/recode CS ⇒ update every row or data disagrees. |
| Coupled facts | Course + instructor stored inside the student row | You cannot record a course/instructor until a student enrols. |

### The three anomalies (the *why* interviewers want)

| Anomaly | Concrete example in this table | Root cause |
|---|---|---|
| **Insert** | A new course "AI" with instructor 204 cannot be added until someone enrols | Course/instructor facts have no home of their own |
| **Update** | Dept 10 is renamed "CSE"; 2 of 5 rows updated, 3 missed ⇒ CS and CSE both exist | `dept_name` stored redundantly, keyed by `dept_id`, not by the row's key |
| **Delete** | 103 Arjun drops CN and his row is deleted ⇒ instructor 203's existence/course is forgotten | Instructor facts live only inside enrolment rows |

> **Say this in the interview:** "Normalization exists to remove these anomalies. Each normal form below removes one specific *kind* of dependency that causes one kind of anomaly — the forms are not arbitrary rules to memorise."

### Why normalisation — consequences of redundant data (LEC-11)

LEC-11 frames it in one line: normalisation is a step towards database optimisation, used **to avoid redundancy — not to store redundant data**. If redundant data is left in place:

1. **Insertion, deletion and updation anomalies arise** (table above) — the *abnormalities* redundancy introduces.
2. **Data inconsistency:** an update must touch every copy; forget one intended place and the database now holds two contradictory values (§1 update-anomaly example).
3. **Bigger database, slower operations:** the same fact stored many times inflates size, and every change/query has to wade through the copies — LEC-11 notes the DB size increases and performance becomes very slow.

### Advantages of normalisation (LEC-11)

| Advantage | What it means in the running example |
|---|---|
| Minimises data redundancy | `dept_name = 'CS'` is stored once in `department`, not per student |
| Greater overall database organisation | Each table describes one kind of thing (student, course, enrolment) |
| Data consistency is maintained | A rename is a one-row update — there are no other copies to miss |
| Smaller storage (consequence of less redundancy) | No repeated names/details bloating every enrolment row |

> **Working definition (LEC-11):** normalisation minimises redundancy from a relation and eliminates undesirable characteristics like insertion, update and deletion anomalies — it divides composite attributes into individual attributes / the larger table into smaller tables, and links them using relationships (foreign keys). The normal form used is the yardstick for how much redundancy has been removed.

### The functional dependencies of this domain (state them before splitting)

Business rules for the running example (used for *every* step below):

```text
F = {
  student_id → student_name, dept_id        -- a student belongs to one dept
  dept_id    → dept_name                    -- a dept has one name
  course_id  → course_name, instructor_id   -- each course has one instructor
  instructor_id → instructor_name
  (student_id, course_id) → grade           -- grade belongs to the enrolment, jointly
}
```

Keep this list visible. *Every* decision in §§5–9 is either "this FD violates form X" or "this split removes that FD from this table." If an interviewer changes one business rule (say, a course gets two instructors), the FD set changes and the normal forms must be re-derived — that is the skill being tested.

---

## 2. Vocabulary You Need (5-line refresher + FDs)

**Keys refresher (LEC-7, condensed):** a *superkey* is any subset of attributes that uniquely identifies each tuple (extras allowed); a *candidate key* is a minimal such subset — it contains no redundant attribute and its value shouldn't be NULL; the *primary key* is the candidate key selected as the identifier (LEC-7: the one with the least attributes); the remaining candidate keys are *alternate keys*. A *foreign key* is an attribute in one (referencing/child) relation that is the PK of another (referenced/parent) relation, cross-referencing the two. A *composite key* uses ≥2 attributes; a *surrogate key* is a synthetic, automatically generated PK (usually an integer). A *prime attribute* is one that belongs to **some** candidate key; non-prime attributes belong to none. (The prime/non-prime distinction becomes load-bearing in §7.)

### Functional dependency `X → Y`

> LEC-11 teaches an FD as *"a relationship between the primary key attribute (usually) of the relation and the other attributes of the relation"*: in `X → Y`, the left side `X` is the **determinant** and the right side `Y` is the **dependent**.

> **Precise form (use this):** `X → Y` holds if, whenever two rows agree on all attributes in `X`, they agree on all attributes in `Y`. `X` *determines* `Y`.

> ⚠️ **Correction to the LEC-11 shorthand:** the determinant is *usually* a key, but it need not be the PK — any attribute set can be a determinant (`dept_id → dept_name` inside a table whose PK is `student_id`). It also need not be a superkey at all; non-superkey determinants are exactly what BCNF forbids (§8). Likewise LEC-11's bracket for non-trivial FDs, "`A ∩ B` is NULL", is wrong: non-trivial only means `B ⊄ A` — partial overlap is allowed, e.g. `{student_id, course_id} → {course_id, grade}` is non-trivial even though `course_id` sits on both sides.

Check it against data: in rows above, every `student_id = 101` row has `student_name = Rahul` — consistent with `student_id → student_name`. Two rows with `student_id = 101` but different names would *violate* the FD.

| Term | Meaning | Example |
|---|---|---|
| Trivial FD | RHS ⊆ LHS; always true, carries no information | `{student_id, student_name} → student_id` |
| Non-trivial FD | RHS ⊄ LHS | `student_id → student_name` |
| Determinant | LHS `X` of an FD | `dept_id` in `dept_id → dept_name` |
| Fully dependent | Non-prime attr depends on the *whole* key, not a part | `grade` on `{student_id, course_id}` |
| Partial dependency | Depends on a *proper part* of a candidate key | `student_name` on `student_id` alone |
| Transitive dependency | `K → X → Y`, `X` not a superkey, `Y` non-prime | `student_id → dept_id → dept_name` |

> ⚠️ **Correction to the simplified lecture wording:** crash-note/LEC-11-style shorthand defines 2NF/3NF in terms of "the composite primary key" and "non-key attributes." The precise definitions use **candidate keys** and **prime attributes**. The chosen PK is arbitrary among candidates; a schema does not become 2NF by picking a convenient PK (see Trap #2 in §12). Interviewers *will* probe this.

---

## 3. Attribute Closure `X⁺` and Finding Candidate Keys

This is the algorithm the lecture notes omit entirely (beyond-source depth, kept deliberately) — and it is the tool you use to *prove* a schema is/isn't in any normal form. Learn it cold.

### 3.1 The closure algorithm

**Definition:** `X⁺` = the set of all attributes determined by `X` using FD set `F`.

```text
repeat until nothing changes:
    for each FD  U → V  in F:
        if U ⊆ current closure:  add V to closure
```

No new FDs are invented — you only propagate. Termination is guaranteed (attributes are finite).

**Worked example** — compute `{student_id, course_id}⁺` for the running example (shorthand: `S`=student_id, `C`=course_id, `SN`=student_name, `D`=dept_id, `DN`=dept_name, `CN`=course_name, `I`=instructor_id, `IN`=instructor_name, `GR`=grade):

| Iteration | FD that fires | Why it fires | Closure now |
|---|---|---|---|
| start | — | — | `{S, C}` |
| 1 | `S → SN, D` | `S` present | `{S, C, SN, D}` |
| 2 | `D → DN` | `D` just added | `{S, C, SN, D, DN}` |
| 3 | `C → CN, I` | `C` present | `{…, CN, I}` |
| 4 | `I → IN` | `I` just added | `{…, IN}` |
| 5 | `(S,C) → GR` | both present | `{S,C,SN,D,DN,CN,I,IN,GR}` = all attributes |

Since `{S,C}⁺` = everything, `{S,C}` is a superkey. Sanity-check minimality: `S⁺ = {S,SN,D,DN}` (no course info) and `C⁺ = {C,CN,I,IN}` (no student info, no grade) — neither alone reaches all attributes, so **`(student_id, course_id)` is a candidate key**. The enrolment row is identified jointly. ✅

### 3.2 Candidate-key algorithm (general case)

```text
1. Let M = attributes that appear on NO right-hand side of any FD.
   Every candidate key MUST contain M (nothing can derive them).
2. Let N = attributes that appear only on right-hand sides.
   No minimal key contains N (they are always derivable once determined inputs exist).
3. Compute M⁺.
   - If M⁺ = all attributes → M is the (only) candidate key. Done.
   - Else, try adding combinations of the remaining attributes in
     increasing size order; each superset whose closure = all attributes
     AND which shrinks to all-attributes closure by removing no single
     attribute is a candidate key.
```

For our schema: never-on-RHS attributes are `S` and `C` (check `F`: RHSs are `SN,D,DN,CN,I,IN,GR`) ⇒ every candidate key contains `{S,C}`; step 1 already gives closure = all ⇒ `{S,C}` is the *only* candidate key. `grade` is RHS-only, so it can never be in a minimal key. Two lines of reasoning replace brute force — use them, then verify minimality explicitly as above.

> **How an interviewer probes:** "Fine, `(student_id, course_id)` is a key. Is `(student_id, course_id, grade)` a candidate key?" → No: superkey yes, candidate no (remove `grade`, still a superkey). "Is there another candidate key?" → Apply steps 1–2; answer: no. That 20-second exchange is the whole point of the algorithm.

---

## 4. Armstrong's Axioms (brief — why closure is trustworthy)

Interviewer asks "how do you *know* `S → DN` follows?" Answer: it's derived, not listed — axioms guarantee derivation is sound and complete (every derivable FD holds in all instances satisfying `F`, and vice versa).

| Axiom | Statement | Reads as |
|---|---|---|
| Reflexivity | `Y ⊆ X ⇒ X → Y` | Trivial FDs are free |
| Augmentation | `X → Y ⇒ XZ → YZ` | Add the same attributes to both sides |
| Transitivity | `X → Y, Y → Z ⇒ X → Z` | Chains compose (this is what *transitive dependency* is) |

Derived rules you will use silently: **union** (`X→Y, X→Z ⇒ X→YZ`), **decomposition** (`X→YZ ⇒ X→Y`), **pseudotransitivity** (`X→Y, WY→Z ⇒ WX→Z`). You almost never cite these by name in an interview — but if asked "prove `student_id → dept_name`", say: "`S→D` and `D→DN`, so by transitivity `S→DN`." That one sentence covers it.

---

## 5. 1NF — Atomic Values

**Rule:** every cell holds one indivisible value from its domain; no repeating groups, no comma-lists, no "columns `phone1, phone2, phone3`".

**Step on the running example:** explode the list into one row per course:

```text
Enr1NF(student_id, student_name, dept_id, dept_name,
       course_id, course_name, instructor_id, instructor_name, grade)
```

| student_id | student_name | dept_id | dept_name | course_id | course_name | instructor_id | grade |
|---|---|---|---|---|---|---|---|
| 101 | Rahul | 10 | CS | DBMS | Database Systems | 201 | A |
| 101 | Rahul | 10 | CS | OS | Operating Systems | 202 | B |
| 102 | Priya | 10 | CS | DBMS | Database Systems | 201 | A |
| 103 | Arjun | 20 | ECE | CN | Computer Networks | 203 | — |

Now `WHERE course_id = 'DBMS'` works, a FK to a course table is possible, and grades attach per (student, course). But redundancy remains: Rahul's name/dept repeat on every row; DBMS's name/instructor repeat for every enrolled student. 1NF fixed *atomicity*, not *redundancy*.

> **Nuance worth saying:** real systems relax 1NF deliberately — PostgreSQL `TEXT[]`/`JSONB` arrays, a comma-list in a log field. That's fine until you need to filter/join/constraint-enforce on the elements. "1NF violation" means "this value is not queryable as a scalar," not "the database will explode."

```sql
-- The smell: un-filterable list (pre-1NF)
-- SELECT * FROM raw_enrol WHERE courses_taken LIKE '%DBMS%';  -- fragile string hack
-- After 1NF: a plain equality predicate
SELECT student_id, grade FROM enr_1nf WHERE course_id = 'DBMS';
```

---

## 6. 2NF — No Partial Dependencies

**Precise rule:** in 1NF, and every **non-prime** attribute depends on the **whole of every candidate key** — not on a proper part of one.

**Diagnosis on `Enr1NF`, candidate key `(student_id, course_id)`:**

| Attribute | Determined by | Verdict |
|---|---|---|
| `student_name`, `dept_id`, `dept_name` | `student_id` alone | ❌ partial — depends on part of the key |
| `course_name`, `instructor_id`, `instructor_name` | `course_id` alone | ❌ partial |
| `grade` | `(student_id, course_id)` jointly | ✅ fully dependent — the only enrolment fact |

Consequences visible in the rows: rename a course ⇒ update every enrolment row; a student with no courses cannot exist; deleting the last DBMS enrolment deletes the course itself. Classic partial-dependency anomalies.

**Fix:** move each partially-dependent group to the table of the thing it actually describes:

```sql
CREATE TABLE student (
  student_id   INT PRIMARY KEY,
  student_name VARCHAR(100) NOT NULL,
  dept_id      INT NOT NULL
);
CREATE TABLE course (
  course_id    INT PRIMARY KEY,
  course_name  VARCHAR(100) NOT NULL,
  instructor_id INT NOT NULL
);
CREATE TABLE enrolment_2nf (
  student_id INT NOT NULL,
  course_id  INT NOT NULL,
  grade      CHAR(1),
  PRIMARY KEY (student_id, course_id),
  FOREIGN KEY (student_id) REFERENCES student(student_id),
  FOREIGN KEY (course_id)  REFERENCES course(course_id)
);
```

`enrolment_2nf` now stores *only* the joint fact (the grade for this student in this course). Note `dept_name`/`instructor_name` are still parked in `student`/`course` — they are fully dependent on those tables' single-column keys, so 2NF passes; §7 removes them.

> ⚠️ **Trap preview (full version in §12):** 2NF only bites when a candidate key is composite. With a single-column candidate key there is no "proper part," so partial dependency is impossible *for that key*. It says nothing about transitive deps — that is 3NF's job.

---

## 7. 3NF — No Transitive Dependencies (the famous exception)

**Precise rule:** for every non-trivial FD `X → A` (A single attribute), either **(i)** `X` is a superkey, or **(ii)** `A` is a prime attribute (part of some candidate key).

**Diagnosis on the 2NF schema:**

```text
student(student_id, student_name, dept_id)   -- student_id → dept_id → dept_name
course(course_id, course_name, instructor_id) -- course_id → instructor_id → instructor_name
```

`dept_name` depends on `student_id` *through* `dept_id` — a non-key attribute depending on another non-key attribute. Same shape for `instructor_name`. The simplified textbook rule ("non-key must not depend on non-key") catches these; the precise rule adds clause (ii), which matters in §8.

**Fix:** one table per determinant-that-isn't-a-key:

```sql
CREATE TABLE department (
  dept_id   INT PRIMARY KEY,
  dept_name VARCHAR(100) NOT NULL UNIQUE
);
CREATE TABLE instructor (
  instructor_id   INT PRIMARY KEY,
  instructor_name VARCHAR(100) NOT NULL
);
-- student gains FOREIGN KEY (dept_id) REFERENCES department(dept_id)
-- course  gains FOREIGN KEY (instructor_id) REFERENCES instructor(instructor_id)
```

Now `dept_name` is stored once per department; renaming CS is a one-row `UPDATE`. Reconstructing the original view is a join:

```sql
SELECT s.student_id, s.student_name, d.dept_name,
       c.course_name, i.instructor_name, e.grade
FROM enrolment_2nf e
JOIN student    s ON s.student_id = e.student_id
JOIN department d ON d.dept_id    = s.dept_id
JOIN course     c ON c.course_id  = e.course_id
JOIN instructor i ON i.instructor_id = c.instructor_id;
-- Dialect note: PostgreSQL supports FULL [OUTER] JOIN; MySQL does not —
-- emulate with LEFT JOIN ... UNION ... RIGHT JOIN ... if ever needed.
```

> **The 30-second spoken version:** "2NF stops a fact about the student being repeated per course; 3NF stops a fact about the department (which is not the student's fact at all) being repeated per student. The chain `key → non-key → non-key` is the transitive dependency 3NF removes."

---

## 8. BCNF — Every Determinant Is a Superkey (and the 3NF Tradeoff)

**Rule:** for every non-trivial FD `X → Y`, `X` must be a **superkey**. No exceptions.

BCNF is *stricter* than 3NF: clause (ii) of 3NF (RHS prime) is dropped. Every BCNF relation is in 3NF, but **not conversely** — the counterexample is the most-asked follow-up in this whole topic, so we build it inside the same enrolment world.

### 8.1 The classic overlapping-candidate-keys example

`teaching_assignment(student_id, course_id, teacher_id)` with rules:

```text
F = { (student_id, course_id) → teacher_id,   -- a student takes a course from one teacher
      teacher_id → course_id }               -- each teacher teaches exactly one course
```

Candidate keys (verify with §3.2 — never-on-RHS = `{student_id}`; then add one of `course_id`/`teacher_id`):

- `{student_id, course_id}` — closure adds `teacher_id` via FD1. ✅
- `{student_id, teacher_id}` — closure adds `course_id` via FD2. ✅

**Is it BCNF?** `teacher_id → course_id`: determinant `teacher_id` is *not* a superkey (its closure is just `{teacher_id, course_id}`). ❌ **Violates BCNF.**

**Is it 3NF?** Check each FD: FD1's LHS `{student_id, course_id}` is a superkey ✅. FD2: LHS not a superkey, but RHS `course_id` **is prime** (part of candidate key `{student_id, course_id}`) ✅ clause (ii). **3NF but not BCNF.** This is the answer to "is every 3NF relation in BCNF?" — *No.*

| student_id | course_id | teacher_id |
|---|---|---|
| 101 | DBMS | 201 |
| 102 | DBMS | 201 |
| 101 | OS | 202 |

(Redundancy remains: teacher 201's single course is repeated per student — but see §9 for why that may be the *right* trade.)

### 8.2 Decomposing to BCNF

Split on the offending FD `teacher_id → course_id`:

```text
teacher_course(teacher_id, course_id)     -- PK teacher_id
student_teacher(student_id, teacher_id)   -- PK (student_id, teacher_id)
```

Both are BCNF (every determinant is a key in its table). The original FD `(student_id, course_id) → teacher_id` now lives in *no single table* — hold that thought for §9.

---

## 9. Lossless Join & Dependency Preservation (Why 3NF Synthesis Exists)

Splitting is only safe if you can recombine without inventing facts. Two properties, one guaranteed, one not.

### 9.1 Lossless join decomposition

Decomposition of `R` into `R1, R2` is **lossless** iff joining the projections always returns exactly the original rows. Test: **lossless iff `(R1 ∩ R2) → R1` or `(R1 ∩ R2) → R2` is in `F⁺`.**

- §8.2 split: intersection = `{teacher_id}`, and `teacher_id → {teacher_id, course_id}` ⇒ **lossless** ✅. No ghost rows on re-join.
- Bad split, e.g. `Enr1NF` → `(student_id, student_name)` + `(course_id, grade)` (empty intersection): the join is a cross product ⇒ every student paired with every grade. **Lossy** ❌.

There is a theorem worth quoting: *BCNF decomposition (repeatedly split on a violating FD) is always lossless.* You never have to fear fact-invention from a textbook BCNF/3NF decomposition — but you *do* have to check the next property.

### 9.2 Dependency preservation

A decomposition is **dependency-preserving** iff every FD in `F` can be enforced by checking constraints *within single decomposed tables* (equivalently, `(∪ projected FDs)⁺ = F⁺`).

In §8.2's BCNF split, `teacher_id → course_id` is preserved. `(student_id, course_id) → teacher_id` is **not**: locally, `student_teacher` happily accepts `(101, 201)` and `teacher_course` accepts `(201, OS)`, yet their join claims student 101 takes OS from teacher 201 — a fact nobody asserted. Enforcing the FD now needs a join-crossing check (trigger/assertion; note PostgreSQL doesn't implement SQL `ASSERTION`, MySQL neither — in practice triggers or app-level transactions).

### 9.3 The tradeoff — the sentence that wins the follow-up

| | 3NF (synthesis) | BCNF (decomposition) |
|---|---|---|
| Redundancy/anomalies | Slightly more (prime-attribute cases only) | Minimal — every determinant is a key |
| Lossless join | ✅ always (synthesis guarantees it) | ✅ always |
| Dependency preservation | ✅ **always** | ❌ may be lost (as above) |
| Local constraint enforcement | Yes — FDs checkable per table | May need cross-table checks |

> **Interviewer-ready answer:** "BCNF is cleaner, but when candidate keys overlap, reaching BCNF can sacrifice dependency preservation — a business rule I can no longer enforce with a PK/UNIQUE constraint alone. In that case I deliberately stay in 3NF: I accept the repeated `teacher_id → course_id` fact because the enrolment rule stays enforceable in one table. In practice: **default to 3NF; go BCNF unless preservation breaks.**"

(For the running enrolment schema of §§5–7, 3NF and BCNF coincide after the splits — determinants `student_id`, `dept_id`, `course_id`, `instructor_id`, `(student_id, course_id)` are all keys. The forms only diverge in the §8 shape.)

---

## 10. 4NF — Multivalued Dependencies

### 10.1 A new kind of dependency

Some facts are independent lists attached to the same entity. Rahul takes courses `{DBMS, OS}` and has hobbies `{Cricket, Music}` — neither list determines or constrains the other. Cramming both into one table forces the cross product:

| student_id | course_id | hobby |
|---|---|---|
| 101 | DBMS | Cricket |
| 101 | DBMS | Music |
| 101 | OS | Cricket |
| 101 | OS | Music |

Add a third course ⇒ insert 2 more rows just to record the course; add a hobby ⇒ insert 2 rows. And a *spurious* combination looks identical to a real one — the table has stopped recording facts and started recording combinations.

### 10.2 Definition

> `X →→ Y` (**X multidetermines Y**) holds if, for any two rows agreeing on `X`, the `Y`-values are independent of the other attributes: the set of `Y` values paired with a given `X` is fixed regardless of the remaining columns. Formally trivial if `Y ⊆ X` or `X ∪ Y` = all attributes.

Here `student_id →→ course_id` and `student_id →→ hobby` both hold (each list is fixed per student, independent of the other list). There may be *no non-trivial FDs at all* — FD-based forms (1NF–BCNF) are blind to this, which is exactly why 4NF exists.

**4NF rule:** in BCNF, and every non-trivial MVD `X →→ Y` has `X` as a superkey.

**Fix:** one table per independent list:

```sql
CREATE TABLE student_course (   -- = enrolment without grade
  student_id INT NOT NULL,
  course_id  INT NOT NULL,
  PRIMARY KEY (student_id, course_id),
  FOREIGN KEY (student_id) REFERENCES student(student_id),
  FOREIGN KEY (course_id)  REFERENCES course(course_id)
);
CREATE TABLE student_hobby (
  student_id INT NOT NULL,
  hobby      VARCHAR(50) NOT NULL,
  PRIMARY KEY (student_id, hobby),
  FOREIGN KEY (student_id) REFERENCES student(student_id)
);
```

Adding a hobby is now one row in one table, forever, regardless of course count. ✅

> **MVD vs FD in one line:** an FD says "same X ⇒ same Y" (one value); an MVD says "same X ⇒ same *set* of Y values, independent of everything else" (a list). If your table starts showing cartesian-product row explosion, suspect an MVD problem.

---

## 11. Summary: The Ladder at a Glance

```text
Raw lists ──1NF──► atomic ──2NF──► no partial dep ──3NF──► no transitive dep
                                                              │  (prime-RHS exception)
                                                              ▼
        4NF ◄──BCNF── every determinant is a superkey
        no non-trivial MVD except by superkeys
```

| Form | Removes | Test (for each non-trivial FD/MVD) | Running-example violation that triggered it |
|---|---|---|---|
| 1NF | Multi-valued/composite cells | every value atomic | `'DBMS, OS'` in one cell |
| 2NF | Partial dependency | non-prime attr ⇏ proper part of any candidate key | `student_name` on `student_id` alone |
| 3NF | Transitive dependency | `X→A`: X superkey **or** A prime | `student_id → dept_id → dept_name` |
| BCNF | Non-superkey determinants (incl. prime-RHS ones) | `X→Y`: X superkey | §8: `teacher_id → course_id` |
| 4NF | Non-trivial MVDs | `X→→Y`: X superkey | `student_id →→ hobby` |

Corrections vs the simplified lecture wording (LEC-11 shorthand), stated explicitly:

1. LEC-11: 2NF = non-prime attributes "fully dependent on PK, cannot depend on part of the PK" → precisely: dependent on the whole of **every candidate key**. PK choice is irrelevant (see Trap #2).
2. LEC-11: 3NF = "non-prime attribute should not depend on [a] non-prime attribute" → the prime-attribute clause (ii) is real, and it is exactly what separates 3NF from BCNF (§8).
3. LEC-11 lists BCNF as "must be in 3NF" and adds "we must not derive prime attribute from any prime or non-prime attribute" — the second clause is garbled/wrong. BCNF is defined directly (every determinant a superkey); BCNF ⇒ 3NF ⇒ 2NF ⇒ 1NF as implications, but you *test* BCNF against its own rule, not by climbing a ladder mechanically. Deriving a prime attribute is fine provided the determinant is a superkey (e.g. `{student_id, course_id} → teacher_id` in §8.1 is BCNF-clean for that FD; §8.1 fails BCNF only on `teacher_id → course_id`, whose determinant is not a superkey).
4. LEC-11's BCNF FD rule ("`A → B`, A must be a superkey") is §8's rule stated correctly — but incomplete without the §9 preservation cost.

---

## 12. Traps, Student Mistakes & How Probing Goes Deeper

### Trap 1 — "Is every 3NF relation in BCNF?" **No.**

Counterexample §8.1: `teaching_assignment(student_id, course_id, teacher_id)`, FDs `(S,C)→T`, `T→C`. In 3NF (RHS `course_id` is prime) but not BCNF (`teacher_id` not a superkey). BCNF ⇒ 3NF, never the reverse. If an interviewer pushes: "and why not just always decompose to BCNF?" → §9.3: dependency preservation.

### Trap 2 — "Do we need 2NF if the PK is a single column?" **Careful — mostly vacuous, but the reasoning matters.**

With a *single-column candidate key*, no proper non-empty subset exists, so partial dependency w.r.t. that key is impossible. **But** normalization is judged against *all candidate keys*, not the PK you picked. Adding a surrogate `enrolment_id` PK over a table whose natural candidate key is `(student_id, course_id)` does **not** make it 2NF — `student_name` still depends on part of a candidate key. Say: "2NF is about candidate keys; a surrogate PK hides the issue, it doesn't remove it." Then add: "and even with a true single-column key everywhere, 3NF transitive deps remain possible — `student_id → dept_id → dept_name` lives in a table whose PK is a single column."

### Trap 3 — "This table is in 3NF." (Interviewer changes one rule.)

E.g. "now a course can have two instructors." `course_id → instructor_id` dies; FD set changes; closures must be recomputed; candidate keys may change. Students who memorised *table shapes* freeze; say "let me redo the FDs" and re-derive. The probe is checking process, not recall.

### Trap 4 — "BCNF decomposition is lossless, so it's always safe/better."

Lossless ≠ dependency-preserving (§9). A SAFE recombination can still leave a business rule unenforceable locally. Conflating the two properties is the single most common interview error here.

### Mistakes students actually make

1. **Testing against the PK instead of candidate keys** (Trap 2) — especially with surrogate PKs.
2. **Forgetting the prime-attribute clause in 3NF**, then declaring §8.1 "not 3NF" — wrong, and it collapses the 3NF/BCNF distinction.
3. **Declaring 2NF violated for a single-column key**, or declaring a table 2NF-clean because the *chosen* PK is single-column while another candidate key is composite.
4. **Calling any repeated value a "transitive dependency"** — repeated `dept_name` is; repeated `grade` per (student, course) is not (it's fully dependent, it's the point of the enrolment row).
5. **Splitting until joins are needed for frequent reads, then blaming normalization** — that's a denormalization decision (§13), not a normalization error.
6. **Treating "1NF = atomic" as dogma** — arrays/`JSONB` are legitimate when you never filter inside them.

### The follow-up chain (what "probes deeper" looks like)

```text
"Normalize this enrolment table."
  → 1NF flatten, spot partial dep → 2NF split, spot transitive → 3NF split
"How do you know (student_id, course_id) is the key?"
  → closure computation (§3.1), minimality check (§3.2)
"Is your 3NF schema in BCNF?"
  → check every determinant is a superkey; here yes
"Construct a schema in 3NF but not BCNF."
  → §8.1 overlapping candidate keys
"Why not decompose that to BCNF?"
  → lossless yes, dependency-preserving no (§9.2); enforceability cost
"When would you break these rules on purpose?"
  → §13
```

If you can walk that chain without looking anything up, this topic is done.

---

## 13. When NOT to Normalize (Deliberate Denormalization)

Normalization optimises **write correctness** in OLTP systems (bank transfers, university enrolment, e-commerce orders). It costs joins on reads. Deliberate denormalization — copying a derived/cacheable fact — is legitimate when *all* of these hold: the read path is hot and measured (e.g. an e-commerce dashboard aggregating order counts per product category millions of times a day), the copied value is derived from a single writer you control, and you accept/document the refresh strategy (materialized view, scheduled recomputation, or write-through cache updated in the same transaction).

Rules of engagement: denormalize the *copy*, never the *source of truth*; keep the normalized tables as the system of record; name the refresh mechanism in the design doc. "I denormalized for performance" without a measured bottleneck and a refresh plan is not an answer — it's a confession.

(OLTP vs OLAP and star schemas are covered in depth in file 06 of this series; the one-liner to remember is: OLTP ⇒ normalized 3NF for safe writes, OLAP ⇒ denormalized/star for scans and aggregation.)

---

## Interview Q&A

**Q1. What is normalization, and why does it exist?**
Splitting a table so each fact is stored once, eliminating insert/update/delete anomalies. Each normal form removes one dependency shape: partial (2NF), transitive (3NF), non-superkey determinant (BCNF), multivalued (4NF) — plus atomicity (1NF).
*Go deeper: §1 anomalies table; §11 ladder.*

**Q2. Define 1NF / 2NF / 3NF / BCNF precisely.**
1NF: atomic values. 2NF: non-prime attributes depend on whole candidate keys, not parts. 3NF: for each `X→A`, X is a superkey or A is prime. BCNF: for each non-trivial `X→Y`, X is a superkey. (Say "candidate key / prime" — not "primary key / non-key.")
*Go deeper: §§5–8 first paragraphs.*

**Q3. Is every BCNF relation in 3NF? Is every 3NF relation in BCNF?**
BCNF ⇒ 3NF always (stricter). 3NF ⇏ BCNF: §8.1, where `teacher_id → course_id` survives 3NF only because `course_id` is prime. When candidate keys overlap, that's the standard shape.
*Go deeper: §8.1 candidate-key check.*

**Q4. How do you find candidate keys from an FD set?**
Compute closures. Attributes never on any RHS belong to every candidate key; RHS-only attributes belong to none. Grow the closure of those mandatory attributes; add smallest subsets until closure = all attributes, then drop any attribute whose removal keeps closure full — what's left is minimal.
*Go deeper: §3.2 algorithm + worked `{S,C}⁺`.*

**Q5. What's the difference between lossless join and dependency preservation? Why does it matter?**
Lossless: re-joining the split tables recreates exactly the original rows (test: intersection determines one side). Dependency-preserving: every original FD is enforceable inside a single resulting table. 3NF synthesis guarantees both; BCNF decomposition guarantees lossless but can lose preservation — which is why we sometimes deliberately stay in 3NF.
*Go deeper: §9.*

**Q6. Our PK is a single surrogate id — is the table automatically 2NF?**
No. 2NF is judged on candidate keys, including the natural composite key the surrogate hides; `student_name` depending on `student_id` alone is still a partial dependency. And transitive deps survive regardless of PK width.
*Go deeper: Trap #2, §12.*

**Q7. What is a multivalued dependency, and give an example.**
`X →→ Y`: for fixed X, the set of Y values is independent of the rest — e.g. a student's course list and hobby list. Storing both in one table creates cross-product rows; 4NF splits them. No FD is violated — that's why it's a separate form.
*Go deeper: §10.*

**Q8. When would you denormalize?**
When a hot read path is measured to be join/aggregation-bound (e.g. a dashboard repeatedly aggregating orders per category) and the copied value/aggregate has a single controlled writer plus a refresh mechanism (materialized view, scheduled recomputation, or transactional write-through update). Normalized tables remain the source of truth. Never denormalize on a guess — measure first.
*Go deeper: §13.*

---

## Self-check (cover and recall)

- [ ] I can state 1NF/2NF/3NF/BCNF/4NF precisely, using *candidate key* and *prime attribute* — and explain why "PK/non-key" phrasing is wrong.
- [ ] I can compute `X⁺` step by step for the §3 example and prove `(student_id, course_id)` is a candidate key (superkey + minimal).
- [ ] I can run the §3.2 candidate-key algorithm on a fresh FD set using the never-on-RHS / RHS-only shortcuts.
- [ ] I can name Armstrong's three axioms and derive `student_id → dept_name` by transitivity in one sentence.
- [ ] For the running example, I can point at each FD and name the exact normal form it violates (partial → 2NF, transitive → 3NF, MVD → 4NF).
- [ ] I can reproduce the §8.1 counterexample (3NF but not BCNF) including both candidate keys and why `course_id` being prime saves it under 3NF.
- [ ] I can state the lossless-join test (intersection determines a side) and explain, with §8.2, a decomposition that is lossless but *not* dependency-preserving.
- [ ] I can explain the 4NF cross-product explosion to a non-DB person in two sentences.
- [ ] I can answer Trap #2 (single-column/surrogate PK vs 2NF) without hesitating.
- [ ] I can give one justified denormalization example with its refresh strategy — and one unjustified one.
