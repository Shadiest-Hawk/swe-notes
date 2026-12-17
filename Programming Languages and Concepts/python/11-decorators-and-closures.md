# 11. Closures & Decorators

> **C++ Mental Model:** Functions in Python are first-class objects. A **decorator** is simply syntactic sugar (`@dec`) for wrapping a function with another function at definition time — similar to higher-order wrapper functions or middleware.

---

## 1. Closures (Functions Remembering Enclosing State)

A closure captures variables from its enclosing function's scope even after the outer function has returned:

```python
def make_multiplier(k: int):
    def mul(x: int) -> int:
        return x * k                # captures `k` from enclosing scope
    return mul

times3 = make_multiplier(3)
print(times3(10))                   # 30
```

> **Late-Binding Loop Closure Gotcha:**
> ```python
> fns = [lambda: i for i in range(3)]
> [f() for f in fns]                # [2, 2, 2] !! All lambdas look up final `i`!
> fns_ok = [lambda i=i: i for i in range(3)]  # [0, 1, 2] (default arg captures value!)
> ```

---

## 2. Writing a Function Decorator

```python
@my_decorator
def greet(name: str) -> str:
    return f"Hello, {name}"

# Is literally equivalent to:
# greet = my_decorator(greet)
```

### Standard Decorator Template (Always Use `@functools.wraps`!)

Without `@functools.wraps(fn)`, the wrapped function loses its `__name__` and `__doc__` (which breaks debuggers, `pytest`, and frameworks like FastAPI!).

```python
import functools
import time
from typing import Callable, ParamSpec, TypeVar

P = ParamSpec("P")
R = TypeVar("R")

def timed(fn: Callable[P, R]) -> Callable[P, R]:
    @functools.wraps(fn)
    def wrapper(*args: P.args, **kwargs: P.kwargs) -> R:
        start = time.perf_counter()
        try:
            return fn(*args, **kwargs)
        finally:
            ms = (time.perf_counter() - start) * 1000
            print(f"{fn.__name__} took {ms:.2f} ms")
    return wrapper

@timed
def work(n: int) -> int:
    return sum(range(n))
```

---

## 3. Parameterized Decorators (3-Layer Pattern)

When a decorator itself takes arguments (e.g. `@retry(times=3)`), you write a **decorator factory** that returns a decorator:

```python
import functools

def retry(times: int = 3):
    def decorator(fn):
        @functools.wraps(fn)
        def wrapper(*args, **kwargs):
            last_err: Exception | None = None
            for _ in range(times):
                try:
                    return fn(*args, **kwargs)
                except Exception as e:
                    last_err = e
            raise last_err  # type: ignore[misc]
        return wrapper
    return decorator

@retry(times=3)
def fetch() -> str:
    ...
```

---

## 4. Useful Built-in & Stdlib Decorators

| Decorator | Module | What It Does |
|---|---|---|
| `@functools.cache` | `functools` | Unbounded memoization (great for top-down DP) |
| `@functools.lru_cache(maxsize=128)` | `functools` | Bounded LRU memoization |
| `@functools.cached_property` | `functools` | Computes property once per instance and caches it |
| `@contextlib.contextmanager` | `contextlib` | Turns a `yield` generator into a `with` context manager |
| `@property` / `@staticmethod` / `@classmethod` | built-in | Class descriptor decorators |
| `@dataclass` | `dataclasses` | Class code-generation decorator |

### Quick `@contextmanager` Example

```python
from contextlib import contextmanager
import time

@contextmanager
def measure(label: str):
    t0 = time.perf_counter()
    try:
        yield                           # body of `with` block runs here
    finally:
        print(f"{label}: {(time.perf_counter() - t0)*1000:.2f} ms")

with measure("sort"):
    sorted(range(100_000, 0, -1))
```
