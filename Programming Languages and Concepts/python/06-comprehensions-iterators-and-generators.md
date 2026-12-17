# 06. Comprehensions, Iterators & Generators

> **C++ Mental Model:** Comprehensions replace boilerplate `vector` fill loops with a single readable expression. Generators are lazy state machines (`yield`) that produce one value at a time with **$O(1)$ memory** (similar to C++20 `std::views` / coroutines, but far simpler).

---

## 1. Comprehensions (List, Set, Dict)

### List Comprehension

```python
# Basic transform: [expr for x in iterable]
squares = [x * x for x in range(6)]                 # [0, 1, 4, 9, 16, 25]

# With filter: [expr for x in iterable if cond]
evens = [x for x in range(10) if x % 2 == 0]        # [0, 2, 4, 6, 8]

# With if-else transform (NOTE: if-else goes BEFORE `for`!)
labels = ["even" if x % 2 == 0 else "odd" for x in range(4)]

# Nested loop (flattening a 2D matrix — outer loop first, inner loop second!)
mat = [[1, 2], [3, 4]]
flat = [val for row in mat for val in row]          # [1, 2, 3, 4]

# 2D initialization (n x m grid)
grid = [[0] * m for _ in range(n)]
```

### Set & Dict Comprehensions

```python
unique_mods = {x % 5 for x in range(20)}            # set[int]
idx_map = {val: i for i, val in enumerate(arr)}     # dict[val, index]
```

> **Readability rule:** Keep comprehensions to 1–2 clauses. If a comprehension becomes hard to read on one line, use a normal `for` loop!

---

## 2. Iterables vs. Iterators

- **Iterable:** Anything you can loop over (`list`, `str`, `dict`, `range`, file handle) — implements `__iter__()`. Can be iterated multiple times.
- **Iterator:** A stateful stream representing the *current position* (`iter(a)`, `map(...)`, `zip(...)`, generators) — implements `__next__()`. **Exhausted after one pass!**

```python
it = iter([10, 20])
next(it)                # 10
next(it)                # 20
next(it, None)          # None (default prevents StopIteration exception!)
```

> **Classic Gotcha:** `z = zip(a, b)` or `m = map(int, s)` returns a **one-shot iterator**, NOT a `list`. Iterating over `z` a second time yields nothing! Wrap in `list(...)` if you need reuse or `len()`.

---

## 3. Essential Reduction & Functional Built-ins

| Function | Purpose | Example / Tip |
|---|---|---|
| `any(iterable)` | `True` if at least one item is truthy (short-circuits!) | `any(x < 0 for x in a)` |
| `all(iterable)` | `True` if all items are truthy (short-circuits!) | `all(x > 0 for x in a)` |
| `sum(iterable, start=0)` | Sum elements | `sum(x * x for x in a)` |
| `min(it, key=..., default=...)` | Minimum (pass `default=` if iterable may be empty!) | `min(a, default=0)` |
| `max(it, key=..., default=...)` | Maximum | `max(words, key=len)` |
| `map(fn, it)` | Lazy transform | `list(map(int, tokens))` |
| `filter(fn, it)` | Lazy filter (`None` filters truthy items) | `list(filter(None, lines))` |

---

## 4. Generators (`yield`) & Generator Expressions

### Generator Expressions: `(...)` instead of `[...]`

A comprehension wrapped in `()` creates a **lazy generator** using $O(1)$ RAM instead of building a full list:

```python
# Computes sum without allocating a temporary list of 10^7 items!
total = sum(x * x for x in range(10_000_000))
```

### Generator Functions (`yield`)

When a function contains `yield`, calling it returns a generator iterator and pauses execution at each `yield`:

```python
def fib_gen(limit: int):
    a, b = 0, 1
    while a <= limit:
        yield a
        a, b = b, a + b

for x in fib_gen(50):
    print(x, end=" ")       # 0 1 1 2 3 5 8 13 21 34
```

### Delegating with `yield from`

Useful for recursive tree/subset generators without building intermediate lists:

```python
def flatten(nested):
    for item in nested:
        if isinstance(item, list):
            yield from flatten(item)
        else:
            yield item
```

---

## 5. Unpacking Operators (`*` and `**`)

```python
a = [1, 2]
b = [3, 4]
merged = [*a, 99, *b]                   # [1, 2, 99, 3, 4]

d1 = {"a": 1, "b": 2}
d2 = {"b": 99, "c": 3}
merged_dict = {**d1, **d2}              # {'a': 1, 'b': 99, 'c': 3} (or `d1 | d2` in Python 3.9+)

# Unpacking into function calls
def point(x: int, y: int) -> None:
    print(x, y)

coords = (5, 10)
point(*coords)                          # calls point(5, 10)
```
