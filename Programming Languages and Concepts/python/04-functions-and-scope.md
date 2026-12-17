# 04. Python Functions, Scope & Recursion

> **C++ Mental Model:** Python passes **object references by value** (like passing a pointer by value: rebinding the parameter doesn't affect the caller, mutating a mutable argument *does*). Python also lacks tail-call optimization and defaults to a **recursion depth limit of `1000`**.

---

## 1. Defining Functions (`def`) & Multiple Returns

```python
def add(a: int, b: int = 0) -> int:
    """Return the sum of a and b."""
    return a + b

# Multiple return values return a tuple (auto-packed / unpacked)
def divmod_pair(a: int, b: int) -> tuple[int, int]:
    return a // b, a % b

q, r = divmod_pair(17, 5)       # q = 3, r = 2
```

- A function with no `return` (or bare `return`) returns `None`.
- You can call arguments by **name (keyword arguments)**: `add(b=5, a=2)`.

### Critical Gotcha: Mutable Default Arguments!

Default argument values are evaluated **once at function definition time**, NOT on each call!

```python
# WRONG: every call shares the SAME list!
def bad_append(x: int, bucket: list[int] = []) -> list[int]:
    bucket.append(x)
    return bucket

# CORRECT: use None sentinel
def good_append(x: int, bucket: list[int] | None = None) -> list[int]:
    if bucket is None:
        bucket = []
    bucket.append(x)
    return bucket
```

---

## 2. Argument Passing & `*args` / `**kwargs`

| Syntax | Meaning | Example |
|---|---|---|
| `*args` | Packs extra positional args into a `tuple` | `def total(*nums): return sum(nums)` |
| `**kwargs` | Packs extra keyword args into a `dict` | `def log(**meta): ...` |
| `/` (before) | Positional-only parameters | `def f(x, /, y): ...` |
| `*` (after) | Keyword-only parameters (great for clear APIs) | `def solve(n, *, debug=False): ...` |

### Pass-by-Object-Reference

- **Immutable arg (`int`, `str`, `tuple`):** Reassigning inside the function never affects the caller.
- **Mutable arg (`list`, `dict`, `set`):**
  - `arr.append(5)` **mutates** the caller's list!
  - `arr = [9, 9]` **rebinds** only the local parameter name; caller is unchanged.

---

## 3. Scope: The LEGB Rule, `global` & `nonlocal`

Python resolves variable names in order: **L**ocal $\to$ **E**nclosing (outer function) $\to$ **G**lobal (module) $\to$ **B**uilt-in (`len`, `max`, ...).

> **Important:** You can **read** outer/global variables freely, but **assigning** (`x = ...` or `x += 1`) inside a function makes Python treat `x` as a *new local variable* (`UnboundLocalError` if read before assignment) unless declared `global` or `nonlocal`!

```python
ans = 0

def solve() -> None:
    best = 0

    def dfs(u: int) -> None:
        nonlocal best           # required to REASSIGN `best` from enclosing `solve()`
        global ans              # required to REASSIGN module-level `ans`
        best += 1
        ans += 1
        # NOTE: mutating a list/dict (e.g. `vis[u] = True` or `res.append(u)`)
        # does NOT require `nonlocal` or `global` because it isn't reassigning the name!
```

> **Clean CP Tip:** In nested functions inside `solve()`, keeping state in mutable containers (like `vis = [False] * n`) or single-element lists avoids `nonlocal`, or simply use `nonlocal` explicitly. Also **never shadow built-ins** like `list`, `sum`, `min`, `max`, `id`, `str` as variable names!

---

## 4. Lambdas & Higher-Order Functions

A `lambda` is a single-expression anonymous function (no statements, no `return` keyword):

```python
square = lambda x: x * x

# Most common use: custom sort keys
pts = [(2, 5), (1, 9), (2, 1)]
pts.sort(key=lambda p: (p[0], -p[1]))   # sort by x asc, then y desc -> [(1, 9), (2, 5), (2, 1)]
```

---

## 5. Recursion, Stack Limit & Memoization (CP Essentials)

Python's default recursion limit is **1000** — an immediate `RecursionError` on DFS over a tree of size $10^5$!

```python
import sys
from functools import cache

# Raise recursion limit for deep trees/DFS (still watch OS stack size on Windows/CP!)
sys.setrecursionlimit(300_000)

# Built-in memoization for DP (Python 3.9+): caches all calls by arguments!
@cache
def fib(n: int) -> int:
    if n <= 1:
        return n
    return fib(n - 1) + fib(n - 2)
```

> **CP Warning:** On Codeforces with $N = 2 \times 10^5$ straight-line trees, even with `setrecursionlimit`, Python recursion frames are large and can segfault/MLE/TLE. When $N > 10^4$, prefer **iterative DFS/BFS** using a `list` stack or `collections.deque`!
