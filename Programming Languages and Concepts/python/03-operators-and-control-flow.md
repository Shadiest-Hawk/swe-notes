# 03. Python Operators & Control Flow

> **C++ Mental Model:** Python replaces `{ ... }` braces with **4-space indentation**, replaces `&& / || / !` with `and / or / not`, and has no `++` / `--` operators. Its superpower in control flow is **chained comparisons** (`0 <= x < n`), **`for ... else`**, and direct iteration over collections.

---

## 1. Operators

### A. Arithmetic & Bitwise

| Operator | Meaning | Notes / C++ Gotcha |
|---|---|---|
| `+`, `-`, `*` | Add, subtract, multiply | Arbitrary precision on `int` |
| `/` | True division (returns `float`) | `5 / 2 == 2.5` |
| `//` | Floor division (`int` if both `int`) | `-5 // 2 == -3` (floors toward $-\infty$) |
| `%` | Remainder (sign of divisor) | `-1 % 5 == 4` (already non-negative for `MOD > 0`) |
| `**` | Exponentiation | `2 ** 10 == 1024`; for modular power use `pow(a, b, mod)` ($O(\log b)$)! |
| `&`, `\|`, `^`, `<<`, `>>` | Bitwise AND, OR, XOR, shifts | Works on arbitrary-size `int`! |
| `~x` | Bitwise NOT (`-(x + 1)`) | Since ints have infinite sign bits, `~5 == -6` (NOT unsigned complement!) |

- **No `++` or `--`:** Use `i += 1` and `i -= 1`.
- **Augmented assignment:** `+=`, `-=`, `*=`, `//=`, `%=`, `**=`, `&=`, `|=`, `^=`, `<<=`, `>>=`.

### B. Comparison, Identity & Membership

```python
# 1. Chained comparisons (equivalent to `0 <= x && x < n && n <= 100` in C++)
if 0 <= x < n <= 100:
    pass

# 2. Value equality (==) vs Object identity (is)
a = [1, 2]
b = [1, 2]
a == b              # True  (same contents)
a is b              # False (different objects in memory)

# ALWAYS use `is` / `is not` for None, NEVER `==`:
if res is not None:
    pass

# 3. Membership (`in` / `not in`)
# O(1) average for set/dict, O(N) for list/tuple/str
if x in seen_set:
    pass
```

### C. Logical & Short-Circuiting

- `and`, `or`, `not` short-circuit just like `&&`, `||`, `!`.
- **Subtle difference:** `and` / `or` return **one of the operands**, not necessarily a `bool`:
  ```python
  name = user_input or "default"    # returns user_input if truthy, else "default"
  ```

### D. Walrus Operator (`:=`, Python 3.8+)

Assigns a variable *inside* an expression (useful in `while` loops or comprehensions):

```python
while (line := sys.stdin.readline().strip()):
    process(line)
```

---

## 2. Conditionals (`if / elif / else` & `match`)

```python
if score >= 90:
    grade = "A"
elif score >= 80:       # `elif`, NOT `else if`
    grade = "B"
else:
    grade = "C"

# Ternary conditional expression (C++ `cond ? a : b`)
ans = "YES" if ok else "NO"
```

### Structural Pattern Matching (`match / case`, Python 3.10+)

Much more powerful than C++ `switch` (no fall-through, supports destructuring & guards):

```python
match cmd:
    case ["move", x, y] if x >= 0 and y >= 0:
        print(f"Moving to ({x}, {y})")
    case ["quit"] | ["exit"]:
        print("Bye")
    case _:             # wildcard default (like `default:` in C++)
        print("Unknown command")
```

---

## 3. Loops (`for`, `while`, and Loop Helpers)

### A. `for` Loops & `range()`

Python `for` is always a **for-each** loop (like C++ `for (auto x : container)`). To loop over indices, iterate over `range(...)`:

```python
# range(stop)              -> 0, 1, ..., stop - 1
# range(start, stop)       -> start, ..., stop - 1
# range(start, stop, step) -> step can be negative!

for i in range(5):              # 0, 1, 2, 3, 4
    pass

for i in range(n - 1, -1, -1):  # reverse loop: n-1 down to 0 (C++: for (int i = n-1; i >= 0; i--))
    pass
```

> `range` is **lazy** ($O(1)$ memory — it does not build a list in RAM).

### B. Essential Loop Built-ins (`enumerate`, `zip`, `reversed`)

```python
a = [10, 20, 30]
b = [1, 2, 3]

# Index + value together (avoid manual `for i in range(len(a)):`)
for i, val in enumerate(a):             # start=1 optional: enumerate(a, 1)
    print(i, val)

# Parallel iteration (stops at shortest sequence)
for x, y in zip(a, b):
    print(x + y)

# Reverse iteration without copying
for x in reversed(a):
    print(x)
```

> **Gotcha:** Never modify (append/remove from) a `list`, `set`, or `dict` while iterating directly over it. Iterate over a copy (`for x in a[:]:`) or build a new collection.

### C. `while`, `break`, `continue`, `pass`

```python
i = 0
while i < n:
    if skip(i):
        i += 1
        continue
    if done(i):
        break
    i += 1
else:
    pass        # `pass` is a no-op placeholder (like `{}` empty block in C++)
```

### D. `for ... else` / `while ... else` (Python-Specific Gem!)

The `else:` block runs **ONLY if the loop finished normally without hitting `break`**. Great for search loops in CP without needing a `bool found = false` flag:

```python
for x in arr:
    if x < 0:
        print("Found negative:", x)
        break
else:
    # Runs only if `break` was NEVER executed
    print("All non-negative")
```
