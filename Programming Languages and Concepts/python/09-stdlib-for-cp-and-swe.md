# 09. Python Standard Library Power Tools (CP & SWE)

> **C++ Mental Model:** Python's standard library replaces most of `<queue>`, `<algorithm>`, `<numeric>`, and `<cmath>` cleanly — once you know which module maps to which STL tool.

---

## 1. `collections`: `deque`, `Counter`, `defaultdict`

| Python | C++ STL Equivalent | Key Operations |
|---|---|---|
| `deque` | `std::deque` / `std::queue` | `append`, `appendleft`, `pop`, `popleft` — all **$O(1)$**! |
| `Counter` | frequency `unordered_map` | `Counter(arr)`, `c.most_common(k)`, `+` / `-` multisets |
| `defaultdict(list)` | `map<K, vector<V>>` auto-init | `adj[u].append(v)` without `if u not in adj:` |

```python
from collections import deque, Counter, defaultdict

# BFS Queue (NEVER use list.pop(0) — that's O(N)!)
q = deque([(0, 0)])
while q:
    r, c = q.popleft()
    q.append((r + 1, c))

# Frequency counting
cnt = Counter("abracadabra")        # Counter({'a': 5, 'b': 2, 'r': 2, 'c': 1, 'd': 1})
print(cnt["z"])                     # 0 (missing key returns 0 without inserting!)

# Adjacency list
adj: defaultdict[int, list[int]] = defaultdict(list)
adj[1].append(2)
```

---

## 2. `heapq` — Priority Queue (Min-Heap)

Python's `heapq` operates on a plain `list` and is **ALWAYS a min-heap** (unlike C++ `priority_queue`, which is a max-heap by default!).

```python
import heapq

pq: list[int] = []
heapq.heappush(pq, 5)
heapq.heappush(pq, 1)
heapq.heappush(pq, 3)

smallest = pq[0]                    # peek min -> 1 (O(1))
x = heapq.heappop(pq)               # pop min  -> 1 (O(log N))

# Heapify an existing list in O(N) (in-place!)
nums = [4, 2, 7, 1]
heapq.heapify(nums)
```

### Max-Heap & Dijkstra Tuple Gotchas

- **Max-heap for numbers:** negate values on push/pop (`heapq.heappush(pq, -x)` and `-heapq.heappop(pq)`).
- **Dijkstra `(dist, node)`:** `heapq` compares tuple elements left-to-right. If `dist` ties, Python compares `node` — make sure the tie-breaker element is comparable (e.g., `int`), not an unorderable object!

---

## 3. `bisect` — Binary Search (`lower_bound` / `upper_bound`)

Requires a **sorted** list:

| Function | C++ Equivalent | Returns |
|---|---|---|
| `bisect_left(a, x)` | `std::lower_bound` | First index `i` where `a[i] >= x` |
| `bisect_right(a, x)` (alias `bisect`) | `std::upper_bound` | First index `i` where `a[i] > x` |

```python
from bisect import bisect_left, bisect_right

a = [1, 2, 2, 2, 5]
lo = bisect_left(a, 2)              # 1
hi = bisect_right(a, 2)             # 4
count_of_2 = hi - lo                # 3

# Python 3.10+: `key=` parameter supported directly!
# bisect_left(items, target, key=lambda item: item.score)
```

---

## 4. `math` — Exact Integer & Combinatorial Math

```python
import math

math.gcd(12, 18, 24)                # 6 (accepts 2+ args!)
math.lcm(4, 6)                      # 12 (Python 3.9+)
math.isqrt(10**30)                  # exact integer floor(sqrt(n)) — NO float precision bug!
math.comb(10, 3)                    # 120 (exact nCr)
math.perm(10, 3)                    # 720 (exact nPr)
math.ceil(5 / 2)                    # 3  (for ints, prefer `(a + b - 1) // b` to avoid float precision loss!)
math.factorial(20)                  # exact arbitrary-precision factorial
```

> **CP Float Warning:** `int(math.sqrt(n))` breaks for $n \approx 10^{18}$ because `float` only has 53 bits of precision! **Always use `math.isqrt(n)`** for exact integer square roots.

---

## 5. `itertools` — Prefix Sums & Combinatorics

```python
from itertools import accumulate, permutations, combinations, product, groupby

# Prefix sums (equivalent to std::partial_sum)
a = [1, 2, 3, 4]
pref = list(accumulate(a, initial=0))   # [0, 1, 3, 6, 10]

# Combinatorics (lazy iterators!)
list(permutations([1, 2, 3]))           # all 3! = 6 permutations
list(combinations([1, 2, 3, 4], 2))     # all C(4, 2) = 6 pairs
list(product([0, 1], repeat=3))         # all 2^3 binary tuples (0,0,0)..(1,1,1)

# Run-length grouping of CONSECUTIVE equal elements
[(ch, len(list(grp))) for ch, grp in groupby("aaabbc")]
# [('a', 3), ('b', 2), ('c', 1)]
```

---

## 6. `functools` — Caching & Custom Comparators

```python
from functools import cache, cmp_to_key

@cache                                  # memoizes DP calls automatically
def solve_dp(i: int, mask: int) -> int:
    ...

# Custom comparator (like C++ bool cmp(a, b)), when `key=` isn't enough:
# Example: largest number concatenation ("9" before "34" because "934" > "349")
strs = ["3", "30", "34", "5", "9"]
strs.sort(key=cmp_to_key(lambda a, b: -1 if a + b > b + a else (1 if a + b < b + a else 0)))
```
