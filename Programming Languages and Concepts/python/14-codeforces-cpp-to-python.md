# 14. Codeforces C++ $\to$ Python Translations (From Your Problem Set)

Side-by-side translations of 5 solutions from your [Problem Set](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set), showing how your C++20 patterns map cleanly into idiomatic, fast Python.

---

## 1. Math / Multi-Testcase I/O — `A_Game_with_Integers`

**Source:** [A_Game_with_Integers.cpp](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set/A_Game_with_Integers.cpp)

**C++ $\to$ Python Shifts:**
- Replace `ios::sync_with_stdio(false); cin.tie(nullptr);` + `while (T--)` with `sys.stdin.buffer.read().split()` and buffered `sys.stdout.write`.
- Replace `cond ? "First" : "Second"` with Python's ternary `"First" if n % 3 else "Second"`.

```python
import sys


def solve() -> None:
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)
    t = int(next(it))
    out = ["First" if int(next(it)) % 3 else "Second" for _ in range(t)]
    sys.stdout.write("\n".join(out) + "\n")


if __name__ == "__main__":
    solve()
```

---

## 2. 1D DP + Frequency Array — `A_Boredom`

**Source:** [A_Boredom.cpp](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set/A_Boredom.cpp)

**C++ $\to$ Python Shifts:**
- No static global arrays or `memset` needed — size `freq` dynamically to `max(a) + 1`.
- No `ll` overflow worries: `freq[i] * i` never overflows.
- Rolling two variables `(prev2, prev1)` avoids allocating an $N \times 2$ `dp` table.

```python
import sys


def solve() -> None:
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)

    n = int(next(it))
    a = [int(next(it)) for _ in range(n)]

    mx = max(a)
    freq = [0] * (mx + 1)
    for x in a:
        freq[x] += 1

    prev2, prev1 = 0, freq[1] if mx >= 1 else 0
    for i in range(2, mx + 1):
        prev2, prev1 = prev1, max(prev1, prev2 + freq[i] * i)

    print(prev1)


if __name__ == "__main__":
    solve()
```

---

## 3. Binary Search on Answer + Slice Sorting — `B_Alyona_and_a_Narrow_Fridge`

**Source:** [B_Alyona_and_a_Narrow_Fridge.cpp](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set/B_Alyona_and_a_Narrow_Fridge.cpp)

**C++ $\to$ Python Shifts:**
- `vector<int> B(mid); ... sort(rall(B));` becomes a single expression: `sorted(a[:mid], reverse=True)`.
- Stepping by 2 (`for (int i = 0; i < size; i += 2)`) becomes `for i in range(0, mid, 2):` — in fact, iterating with step `2` handles both even and odd `mid` cleanly (when `mid` is odd, the last unpaired bottle `b[mid - 1]` is checked automatically!).
- Notice `check(mid)` works cleanly for `n = 1` as well (`b[0] <= h`).

```python
import sys


def solve() -> None:
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)

    n = int(next(it))
    h = int(next(it))
    a = [int(next(it)) for _ in range(n)]

    def check(mid: int) -> bool:
        b = sorted(a[:mid], reverse=True)
        shelf = 0
        for i in range(0, mid, 2):
            shelf += b[i]
            if shelf > h:
                return False
        return True

    lo, hi, ans = 0, n, 0
    while lo <= hi:
        mid = (lo + hi) // 2
        if check(mid):
            ans = mid
            lo = mid + 1
        else:
            hi = mid - 1

    print(ans)


if __name__ == "__main__":
    solve()
```

---

## 4. 2xN Grid BFS — `C_Arrow_Path`

**Source:** [C_Arrow_Path.cpp](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set/C_Arrow_Path.cpp)

**C++ $\to$ Python Shifts:**
- `queue<pair<int, int>>` becomes `collections.deque` (never use `list.pop(0)`, which is $O(N)$!).
- `auto [x, y] = q.front(); q.pop();` becomes `x, y = q.popleft()`.
- Bounds helper `in(x, y)` becomes a chained comparison: `0 <= nx < 2 and 0 <= ny < n`.

```python
from collections import deque
import sys


def solve() -> None:
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)

    t = int(next(it))
    dirs = ((1, 0), (0, 1), (-1, 0), (0, -1))
    out: list[str] = []

    for _ in range(t):
        n = int(next(it))
        g = [next(it).decode(), next(it).decode()]

        vis = [[0] * n for _ in range(2)]
        q: deque[tuple[int, int]] = deque([(0, 0)])
        vis[0][0] = 1

        while q:
            x, y = q.popleft()
            for dx, dy in dirs:
                nx, ny = x + dx, y + dy
                if not (0 <= nx < 2 and 0 <= ny < n) or vis[nx][ny] == 1:
                    continue
                vis[nx][ny] = 1
                ny += -1 if g[nx][ny] == "<" else 1
                if vis[nx][ny] == 2:
                    continue
                vis[nx][ny] = 2
                q.append((nx, ny))

        out.append("Yes" if vis[1][n - 1] != 0 else "No")

    sys.stdout.write("\n".join(out) + "\n")


if __name__ == "__main__":
    solve()
```

---

## 5. Kosaraju SCC + Modular Math — `C_Checkposts`

**Source:** [C_Checkposts.cpp](/mnt/d/Coding%20Materials/Competitive%20Programming/Codeforces/Problem%20Set/C_Checkposts.cpp)

**C++ $\to$ Python Shifts (Crucial CP Lessons!):**
1. **No `modnum` struct needed:** Python `int` never overflows `i64` before `% MOD`, so `(ways * cnt) % MOD` is exact and concise.
2. **Iterative DFS instead of recursive `this auto &&self`:** With $N \le 10^5$, deep graphs hit Python's `1000` recursion limit and consume huge stack RAM even with `setrecursionlimit`. An explicit `(node, edge_idx)` stack for Pass 1 post-order and a simple stack for Pass 2 are **safe and fast**.

```python
import sys


def solve() -> None:
    MOD = 1_000_000_007
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)

    n = int(next(it))
    cost = [int(next(it)) for _ in range(n)]
    m = int(next(it))

    adj: list[list[int]] = [[] for _ in range(n)]
    adj_t: list[list[int]] = [[] for _ in range(n)]
    for _ in range(m):
        u = int(next(it)) - 1
        v = int(next(it)) - 1
        adj[u].append(v)
        adj_t[v].append(u)

    # Pass 1: Iterative post-order DFS on original graph
    visited = [False] * n
    order: list[int] = []
    for start in range(n):
        if visited[start]:
            continue
        stack = [(start, 0)]
        visited[start] = True
        while stack:
            v, idx = stack[-1]
            if idx < len(adj[v]):
                stack[-1] = (v, idx + 1)
                u = adj[v][idx]
                if not visited[u]:
                    visited[u] = True
                    stack.append((u, 0))
            else:
                stack.pop()
                order.append(v)

    # Pass 2: Iterative DFS on transposed graph in reverse finish order
    comp_id = [-1] * n
    total_min = 0
    ways = 1
    cid = 0

    for start in reversed(order):
        if comp_id[start] != -1:
            continue
        comp_id[start] = cid
        stack_scc = [start]
        mn = cost[start]
        cnt = 0

        while stack_scc:
            v = stack_scc.pop()
            if cost[v] < mn:
                mn = cost[v]
                cnt = 1
            elif cost[v] == mn:
                cnt += 1
            for u in adj_t[v]:
                if comp_id[u] == -1:
                    comp_id[u] = cid
                    stack_scc.append(u)

        total_min += mn
        ways = (ways * cnt) % MOD
        cid += 1

    print(total_min, ways)


if __name__ == "__main__":
    solve()
```
