# 02. Python Input & Output

> **C++ Mental Model:** Standard `input()` / `print()` is great for interactive scripts, while competitive programming ($N \ge 10^5$) needs `sys.stdin` / `sys.stdout` (the Python equivalent of `ios::sync_with_stdio(false); cin.tie(nullptr);`).

---

## 1. Standard Output: `print()`

```python
print("Hello, World!")              # prints with trailing '\n'
print("A", "B", "C")                # A B C  (default sep=' ')
print("A", "B", sep=", ", end="")   # A, B   (no trailing newline)

# Unpacking a list/tuple with *
ans = [10, 20, 30]
print(*ans)                         # 10 20 30
print(*ans, sep="\n")               # one per line

# Formatting
pi = 3.1415926535
print(f"{pi:.6f}")                  # 3.141593 (fixed 6 decimal places)
print(f"{42:05d}")                  # 00042    (zero-padded width 5)
```

---

## 2. Standard Input: `input()` (Basics)

`input()` reads **one line** from `stdin` as a `str` and strips the trailing `\n`.

```python
# Single string (strip removes any extra '\r' or trailing spaces)
s = input().strip()

# Single integer
n = int(input())

# Two or more integers on the same line
a, b = map(int, input().split())

# Entire line of integers into a list
arr = list(map(int, input().split()))
```

### `.split()` vs `.split(" ")`

- **Always prefer `.split()`** (no argument): splits on *any* whitespace run (`"  1   2\n"` $\to$ `["1", "2"]`).
- `.split(" ")` splits strictly on single spaces and produces empty strings `""` if there are double spaces or trailing spaces.

---

## 3. Fast I/O for Competitive Programming

Calling `input()` and `print()` inside a $10^5$-iteration loop causes **TLE** because each call incurs Python function/flush overhead.

### Method A: Fast Line Reader (`sys.stdin.readline`)

Drop-in replacement for `input()`, fast when input structure is strictly line-based:

```python
import sys

input = sys.stdin.readline

n = int(input())
s = input().strip()                 # IMPORTANT: readline keeps '\n'! Always .strip() for strings
a = list(map(int, input().split()))
```

> **Gotcha:** `sys.stdin.readline()` returns `""` (empty string) at EOF and keeps `"\n"` at the end of normal lines. `int()` and `.split()` ignore `"\n"`, but string comparisons (`if s == "YES"`) will **fail** unless you `.strip()`.

### Method B: Fast Token Iterator (Closest to C++ `cin >> x`)

Reads all of `stdin` at once as bytes/tokens. Handles arbitrary line breaks (e.g., an array split across multiple lines) and is the fastest common Python CP pattern:

```python
import sys


def solve() -> None:
    data = sys.stdin.buffer.read().split()
    if not data:
        return
    it = iter(data)

    t = int(next(it))
    out: list[str] = []

    for _ in range(t):
        n = int(next(it))
        arr = [int(next(it)) for _ in range(n)]
        out.append(str(sum(arr)))

    sys.stdout.write("\n".join(out) + "\n")


if __name__ == "__main__":
    solve()
```

- `sys.stdin.buffer.read().split()` splits raw `bytes` (faster and uses less memory than decoding to `str` first).
- `int(b"123")` works directly on `bytes`!
- For a text token, decode it: `s = next(it).decode()` (e.g., `next(it).decode()` gives `str`).

### Fast Output Summary

- Collect answers as strings in `out = []`, then write once:
  ```python
  sys.stdout.write("\n".join(out) + "\n")
  ```
- **Interactive problems warning:** Never buffer output or `read()` all of `stdin` in interactive problems. Use `sys.stdin.readline()` and `print(..., flush=True)` (or `sys.stdout.flush()`).

---

## 4. Common I/O Patterns (CP & Scripting)

### Reading a $N \times M$ Grid

```python
import sys
input = sys.stdin.readline

n, m = map(int, input().split())
grid = [list(input().strip()) for _ in range(n)]   # mutable 2D char grid
# or immutable rows:
rows = [input().strip() for _ in range(n)]
```

### Reading Until EOF

```python
import sys

for line in sys.stdin:
    line = line.strip()
    if not line:
        continue
    # process line
```

### Debug Output (`stderr`) & Local File Redirection

```python
import sys

# Print debug info to stderr (ignored by Online Judges)
print(f"DEBUG: x={x}, arr={arr}", file=sys.stderr)

# Local file testing (equivalent to freopen in C++)
# Better: run `python3 sol.py < input.txt` in terminal, or:
# sys.stdin = open("input.txt", "r")
# sys.stdout = open("output.txt", "w")
```
