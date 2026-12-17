# 05. Python Strings & Core Collections (`str`, `list`, `tuple`, `set`, `dict`)

> **C++ Mental Model:** Python's 4 core collections (`list`, `tuple`, `set`, `dict`) cover what you usually use `vector`, `pair`/`tuple`, `unordered_set`, and `unordered_map` for in C++ — plus slicing (`[l:r:step]`) and insertion-ordered `dict`s built right into the language.

---

## 1. Strings (`str`) — Immutable Sequences

### Slicing & Indexing

```python
s = "abcdef"
s[0]            # 'a'
s[-1]           # 'f' (last char)
s[1:4]          # "bcd" (indices 1, 2, 3)
s[:3]           # "abc"
s[3:]           # "def"
s[::-1]         # "fedcba" (reversed copy)
```

### Essential `str` Methods

| Method | Behavior | Example |
|---|---|---|
| `s.split(sep)` | Split into `list[str]` | `"a,b,c".split(",")` $\to$ `['a', 'b', 'c']` |
| `sep.join(iter)` | Join strings in $O(\sum \|s_i\|)$ | `" ".join(["1", "2"])` $\to$ `"1 2"` |
| `s.strip()` / `lstrip()` / `rstrip()` | Trim whitespace (or given chars) | `"  hi\n".strip()` $\to$ `"hi"` |
| `s.find(sub)` / `s.index(sub)` | First index (`find` returns `-1`; `index` raises) | `"hello".find("ll")` $\to$ `2` |
| `s.count(sub)` | Count non-overlapping occurrences | `"aba".count("a")` $\to$ `2` |
| `s.replace(old, new)` | Return modified copy | `"a-b".replace("-", "_")` |
| `s.startswith(p)` / `s.endswith(p)` | Prefix/suffix check | `"file.py".endswith(".py")` |
| `s.lower()` / `s.upper()` | Case conversion | `"Abc".lower()` $\to$ `"abc"` |
| `s.isdigit()` / `s.isalpha()` / `s.isalnum()` | Character class checks | `"123".isdigit()` $\to$ `True` |

> **CP Trick:** `ord(c) - ord('a')` maps `'a'..'z'` to `0..25`. To mutate a string in-place, convert to `chars = list(s)` and finish with `"".join(chars)`.

---

## 2. Lists (`list`) — Dynamic Arrays (`std::vector`)

### Core Operations & Time Complexity

| Operation | Code | Time Complexity |
|---|---|---|
| Index / assign | `a[i]`, `a[-1]` | $O(1)$ |
| Push / pop back | `a.append(x)`, `a.pop()` | $O(1)$ amortized |
| Pop / insert at front or index `i` | `a.pop(0)`, `a.insert(i, x)` | **$O(N)$** (use `collections.deque` for $O(1)$ front pop!) |
| Extend by iterable | `a.extend(b)` (or `a += b`) | $O(\|b\|)$ |
| Slice copy | `b = a[l:r]` | $O(r - l)$ |
| Delete slice / index | `del a[i]`, `del a[l:r]` | $O(N)$ |
| Membership / index / remove by value | `x in a`, `a.index(x)`, `a.remove(x)` | $O(N)$ |
| Reverse / clear | `a.reverse()`, `a.clear()` | $O(N)$ |
| Sort in-place / new sorted list | `a.sort(...)`, `sorted(a, ...)` | $O(N \log N)$ (Timsort — stable!) |

### Sorting Idioms

```python
a = [3, 1, 4, 1, 5]
a.sort()                            # in-place ascending -> returns None! (DON'T write `a = a.sort()`)
a.sort(reverse=True)                # in-place descending
b = sorted(a)                       # returns a NEW sorted list, leaves `a` intact

# Multi-key sorting (tuples compare element-by-element!)
items = [("bob", 20), ("alice", 20), ("dave", 15)]
items.sort(key=lambda x: (-x[1], x[0]))   # score desc, name asc
```

### Extended Unpacking (`*`)

```python
first, *mid, last = [10, 20, 30, 40]   # first=10, mid=[20, 30], last=40
```

---

## 3. Tuples (`tuple`) — Immutable Sequences (`std::pair` / `std::tuple`)

```python
p = (3, 4)
x, y = p                    # unpacking
singleton = (42,)           # trailing comma required! (42) is just int 42
```

- **Why use tuples?**
  1. Faster and smaller memory footprint than `list`.
  2. **Hashable** (if all elements are immutable), so `(r, c)` can be a `set` element or `dict` key (like `visited.add((r, c))` in BFS!).

---

## 4. Sets (`set` & `frozenset`) — Hash Sets (`std::unordered_set`)

```python
s = {1, 2, 3}
empty = set()               # NEVER `{}`, which creates an empty dict!

s.add(4)                    # O(1) avg
s.discard(99)               # O(1) avg, safe if missing (`s.remove(99)` raises KeyError!)
if 2 in s: pass             # O(1) avg
```

### Mathematical Set Operations

| Operation | Operator | Method |
|---|---|---|
| Union | `a \| b` | `a.union(b)` |
| Intersection | `a & b` | `a.intersection(b)` |
| Difference | `a - b` | `a.difference(b)` |
| Symmetric Diff | `a ^ b` | `a.symmetric_difference(b)` |
| Subset check | `a <= b` | `a.issubset(b)` |

- `frozenset` is an immutable, hashable `set` (can be a `dict` key or element of another `set`).

---

## 5. Dictionaries (`dict`) — Insertion-Ordered Hash Maps (`std::unordered_map`)

```python
freq: dict[str, int] = {}
freq["apple"] = freq.get("apple", 0) + 1    # safe default lookup (`0` if missing)

# Checking & deleting
if "apple" in freq:
    val = freq.pop("apple")                 # removes & returns value (or `freq.pop(k, None)`)

# Iterating
for k in freq: pass                         # keys
for v in freq.values(): pass                # values
for k, v in freq.items(): pass              # (key, value) pairs
```

- **Key rule:** Keys must be **hashable** (`int`, `str`, `tuple` of immutables, `frozenset`). Lists and dicts cannot be keys.

### CP Anti-Hash Warning (`int` keys in `set`/`dict`)

CPython's `hash(x)` for small integers is `x` itself (`hash(42) == 42`), which makes Codeforces anti-hash tests cause $O(N^2)$ collisions on `set[int]` / `dict[int, V]`!

```python
import random
RAND = random.getrandbits(30)

# XOR keys with RAND when storing adversarial integers:
seen.add(x ^ RAND)
cnt[x ^ RAND] = cnt.get(x ^ RAND, 0) + 1
```
