# 07. Error Handling, Context Managers & Files

> **C++ Mental Model:** Python's `try / except / finally` works like `try / catch`, with **context managers (`with`)** filling the role of C++ **RAII** (automatically closing files/locks even if an exception occurs).

---

## 1. Exception Handling (`try / except / else / finally`)

```python
try:
    x = int(raw)
    ans = 100 // x
except ValueError as e:
    print(f"Not an integer: {e}")
except ZeroDivisionError:
    print("Cannot divide by zero")
except (KeyError, IndexError):      # catch multiple exception types together
    print("Missing key or index")
else:
    # Runs ONLY if `try` succeeded with NO exception
    print("Result:", ans)
finally:
    # ALWAYS runs (even after return or exception) — cleanup code
    print("Done")
```

### Best Practices

- **Catch specific exceptions**, not bare `except:` (bare `except:` catches `KeyboardInterrupt` and `SystemExit` too!). If you need a broad catch, use `except Exception as e:`.
- **EAFP ("Easier to Ask for Forgiveness than Permission"):** Python often prefers `try / except KeyError` over pre-checking `if k in d:` when the happy path dominates, though `d.get(k)` is cleanest for simple dict lookups.

### Raising & Custom Exceptions

```python
def withdraw(amount: int) -> None:
    if amount <= 0:
        raise ValueError(f"amount must be positive, got {amount}")

# Custom exception
class InsufficientFundsError(Exception):
    pass
```

### Assertions (`assert`)

```python
assert 0 <= idx < n, f"idx out of range: {idx}"
```

> `assert` raises `AssertionError` if false (and is stripped when running `python -O`, so **never** use `assert` for input validation in production—use `if ...: raise ValueError(...)`).

---

## 2. Context Managers (`with`) — Python's RAII

A context manager guarantees setup (`__enter__`) and cleanup (`__exit__`) even if an exception is raised inside the block.

```python
with open("data.txt", "r", encoding="utf-8") as f:
    content = f.read()
# `f` is automatically closed here, even if an error occurred!
```

Multiple context managers in one `with`:

```python
with open("in.txt", "r") as fin, open("out.txt", "w") as fout:
    fout.write(fin.read())
```

---

## 3. File I/O & `pathlib.Path`

### Classic `open()` Modes

| Mode | Meaning |
|---|---|
| `"r"` | Read text (default; error if file missing) |
| `"w"` | Write text (**truncates** existing file or creates new) |
| `"a"` | Append text |
| `"rb"` / `"wb"` | Read / write raw `bytes` (images, binary data) |

Reading patterns inside `with open(...) as f:`:
- `f.read()` $\to$ entire file as one `str`
- `f.readlines()` $\to$ `list[str]` (includes `\n`)
- `for line in f:` $\to$ lazy line-by-line iteration ($O(1)$ memory for huge files!)

### Modern Path Handling: `pathlib.Path` (Prefer over `os.path`)

```python
from pathlib import Path

p = Path("notes") / "python" / "demo.txt"   # `/` operator joins paths cross-platform!
p.parent.mkdir(parents=True, exist_ok=True) # create directories safely

p.write_text("hello\nworld\n", encoding="utf-8")
text = p.read_text(encoding="utf-8")

if p.exists() and p.is_file():
    print(p.name, p.stem, p.suffix)         # demo.txt, demo, .txt

# Globbing files
for py_file in Path(".").rglob("*.py"):
    print(py_file)
```
