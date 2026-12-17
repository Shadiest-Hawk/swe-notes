# 01. Python Data Types & Variables

> **C++ Mental Model:** In C++, a variable is a typed memory slot (`int x = 5;`). In Python, a variable is a **name (reference) bound to a dynamically typed object** in memory. Types belong to objects, not variable names.

---

## 1. Variables, Typing & Mutability

```python
x = 10                  # int
x = "hello"             # allowed: 'x' now points to a str object

# Optional type hints (checked by mypy/pyright/IDE, NOT enforced at runtime)
n: int = 100_000
mod: int = 10**9 + 7
pi: float = 3.14159
```

- Check type at runtime with `type(x)` or `isinstance(x, int)`.
- **No `const` keyword:** Convention uses `UPPER_SNAKE_CASE` for constants (e.g., `MOD = 1_000_000_007`, `INF = 10**18`).
- **Underscores in numeric literals:** `1_000_000_007` (same idea as `1'000'000'007` in C++).

### Mutability vs. Immutability (Critical Reference Gotcha)

| Category | Types | Behavior on `b = a` |
|---|---|---|
| **Immutable** | `int`, `float`, `bool`, `str`, `tuple`, `frozenset`, `bytes` | Reassigning `b += 1` creates a new object; `a` is unchanged. |
| **Mutable** | `list`, `dict`, `set`, `bytearray` | `b` and `a` point to the **same object**. `b.append(5)` mutates `a` too! |

```python
a = [1, 2, 3]
b = a               # alias (like C++ reference vector<int>& b = a)
b.append(4)         # a is now [1, 2, 3, 4]

c = a.copy()        # shallow copy (or a[:]) — independent outer list
```

---

## 2. Numeric Types

### A. `int` — Arbitrary-Precision Integers

Python has **no `int32` / `int64` / `__int128` distinction**. Every `int` grows dynamically to fit any number until RAM runs out.

```python
a = 10**100                     # works natively, zero overflow!
hex_val = 0xFF                  # 255
bin_val = 0b1010                # 10
oct_val = 0o755                 # 493
```

> **CP Note:** You never overflow `int`, which is great for combinatorics and big-int math. However, huge integers ($> 10^{1000}$) are slower than machine 64-bit arithmetic, and Python throws `ValueError` if converting an `int` with $> 4300$ digits to `str` by default (`sys.set_int_max_str_digits`).

### B. `float` — 64-Bit IEEE-754 (`double` / `f64`)

```python
eps = 1e-9
inf = float("inf")
neg_inf = float("-inf")
nan = float("nan")
```

- Floating-point precision caveat (same as C++ `double`): `0.1 + 0.2 == 0.3` is `False`. Use `math.isclose(a, b, rel_tol=1e-9)` or `abs(a - b) < 1e-9`.
- For exact decimal math (e.g., currency), use `from decimal import Decimal`.
- **CP Tip:** Prefer integer `INF = 10**18` over `float("inf")` when working with integer DP/distances so types stay `int` (avoids float precision loss above $2^{53}$).

### C. Division & Modulo vs. C++ (Major Gotcha!)

| Expression | Python Result | C++ (`int`) Result | Why |
|---|---|---|---|
| `5 / 2` | `2.5` (`float`) | `2` | `/` is **always** true float division in Python |
| `5 // 2` | `2` (`int`) | `2` | `//` is floor division |
| `-5 // 2` | **`-3`** | **`-2`** | Python floors toward $-\infty$; C++ truncates toward $0$ |
| `int(-5 / 2)` | `-2` | `-2` | Truncate toward $0$ explicitly (`math.trunc`) |
| `-1 % 5` | **`4`** | **`-1`** | Python `%` always takes the sign of the divisor (`0 <= r < m` for `m > 0`) |

> **CP Advantage:** Because `-1 % MOD` in Python is already `MOD - 1`, you don't need `((x % MOD) + MOD) % MOD`!

### D. `complex`

Built-in complex numbers use `j` instead of `i`: `z = 3 + 4j` (`z.real`, `z.imag`, `abs(z)` = `5.0`).

---

## 3. Booleans (`bool`) & `None`

### `bool`

- Values: `True`, `False` (capitalized).
- `bool` is a subclass of `int`: `True == 1`, `False == 0`, so `sum([True, False, True]) == 2`.
- Logical operators are words: `and`, `or`, `not` (not `&&`, `||`, `!`).

### Truthiness (Falsy vs. Truthy)

In `if x:`, Python evaluates truthiness automatically:
- **Falsy:** `False`, `None`, `0`, `0.0`, `""`, `[]`, `()`, `{}`, `set()`
- **Truthy:** Everything else (non-zero numbers, non-empty strings/containers).

### `None`

Python's null/absent value (`NoneType`), analogous to `nullptr` or `std::nullopt`.

```python
ans: int | None = None
if ans is None:         # ALWAYS use 'is None' / 'is not None', not '=='
    pass
```

---

## 4. Characters & Strings (`str`)

Python has **no separate `char` type** — a character is just a `str` of length 1.

```python
c = 'a'                         # type(c) is str, len(c) == 1
code = ord('a')                 # 97  (char -> ASCII/Unicode int)
ch = chr(97)                    # 'a' (int -> char)

s = "codeforces"
first = s[0]                    # 'c'
last = s[-1]                    # 's' (negative indexing from end!)
sub = s[0:4]                    # "code" (slice [l:r), end exclusive)
rev = s[::-1]                   # "secrofedoc"

# Formatted strings (f-strings)
x = 3.1415926
msg = f"val = {x:.3f}, len = {len(s)}"
```

- Strings are **immutable**: `s[0] = 'C'` raises `TypeError`.
- Building strings in a loop: collect pieces in a `list` and call `"".join(parts)` at the end instead of repeated `s += ...`.

---

## 5. Core Built-in Collections (Quick Overview)

Detailed operations are covered in Module 05; here are the type signatures and C++ equivalents:

| Python Type | C++ Equivalent | Literal / Empty | Key Gotcha |
|---|---|---|---|
| `list` | `std::vector<T>` | `[1, 2, 3]`, `[]` | Can hold mixed types; `[0] * n` is safe, **never** `[[0] * m] * n` (aliases rows!) |
| `tuple` | `std::pair` / `std::tuple` | `(1, 2)`, `(1,)` | Immutable; 1-element tuple **needs trailing comma** `(1,)` |
| `set` | `std::unordered_set<T>` | `{1, 2}`, `set()` | **`{}` creates an empty `dict`**, NOT an empty `set`! |
| `dict` | `std::unordered_map<K, V>` | `{"a": 1}`, `{}` | Preserves insertion order; keys must be hashable (immutable) |

```python
# 2D grid initialization (n rows x m cols) — CORRECT vs WRONG
grid = [[0] * m for _ in range(n)]      # Correct: n independent row lists
# bad = [[0] * m] * n                   # WRONG: all rows reference the exact same list!
```

---

## 6. Type Conversions (Casting)

| Conversion | Syntax | Notes |
|---|---|---|
| To `int` | `int("42")`, `int(3.9)` (`3`), `int("101", 2)` (`5`) | Truncates floats toward `0`; second arg sets base (`2`–`36`) |
| To `float` | `float("3.14")`, `float(5)` | |
| To `str` | `str(123)` | |
| To `bool` | `bool(x)` | `bool("False")` is `True` (non-empty string!) |
| To container | `list("abc")` (`['a', 'b', 'c']`), `set([1, 1, 2])` | |
| Char <-> Int | `ord('A')` (`65`), `chr(65)` (`'A'`) | |

---

## 7. Quick C++ -> Python Type Mapping

| C++ | Python | Notes |
|---|---|---|
| `int` / `long long` / `__int128` | `int` | Unlimited precision |
| `double` | `float` | 64-bit IEEE-754 |
| `bool` | `bool` | `True` / `False` |
| `char` | `str` (length 1) | `ord()` / `chr()` for arithmetic |
| `std::string` | `str` | Immutable Unicode |
| `std::vector<T>` | `list[T]` | Dynamic array |
| `std::pair<A, B>` | `tuple[A, B]` | Immutable |
| `std::unordered_map<K, V>` | `dict[K, V]` | Insertion-ordered hash map |
| `std::unordered_set<T>` | `set[T]` | Hash set |
| `std::nullopt` / `nullptr` | `None` | Check with `is None` |
