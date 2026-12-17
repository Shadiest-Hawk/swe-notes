# 10. Advanced Typing, Protocols & Generics

> **C++ Mental Model:** Python type hints are checked statically by tools (`mypy`, `pyright`) and ignored at runtime. Think of `Protocol` as C++20 **concepts** (structural duck-typing checked at compile time) and Python 3.12+ `[T]` syntax as C++ **templates** without code bloat.

---

## 1. Modern Type Syntax (Python 3.10–3.12+)

Prefer built-in lowercase generics (`list[int]`, `dict[str, int]`) and `|` unions over legacy `typing.List`, `typing.Optional`:

```python
from typing import Callable, Final, Literal, TypedDict

MOD: Final[int] = 1_000_000_007        # constant hint (checker forbids reassignment)

# Unions & Optional
def find_idx(arr: list[int], target: int) -> int | None:
    ...

# Literal types (enum-like string/int constraints)
Direction = Literal["U", "D", "L", "R"]

# Callable[[ArgTypes], ReturnType]
def apply(x: int, fn: Callable[[int], int]) -> int:
    return fn(x)

# Python 3.12+ `type` statement for aliases
type Point = tuple[int, int]
type AdjList = list[list[int]]
```

---

## 2. `TypedDict` — Typing JSON / Dictionary Payloads

When a `dict` has fixed schema keys (common in APIs/configs):

```python
class ProblemMeta(TypedDict):
    id: int
    title: str
    rating: int | None

p: ProblemMeta = {"id": 455, "title": "Boredom", "rating": 1500}
```

---

## 3. Generics (Python 3.12+ PEP 695 vs. Legacy `TypeVar`)

Python 3.12 introduced clean bracket syntax (no manual `TypeVar` boilerplate needed!):

```python
# Modern Python 3.12+ generic function & class
def first[T](items: list[T]) -> T | None:
    return items[0] if items else None

class Stack[T]:
    def __init__(self) -> None:
        self._data: list[T] = []

    def push(self, item: T) -> None:
        self._data.append(item)

    def pop(self) -> T:
        return self._data.pop()
```

*(For Python 3.10/3.11 compatibility, you'll still see `T = TypeVar("T")` and `class Stack(Generic[T]):` in older codebases.)*

---

## 4. `Protocol` — Structural Subtyping (Static Duck Typing)

In C++ OOP you inherit from an abstract base class (`virtual` methods). In Python, `Protocol` defines a **shape/interface**: any class that implements the matching methods satisfies it *without* inheriting from it!

```python
from typing import Protocol

class Serializable(Protocol):
    def to_json(self) -> str: ...

class User:                             # Notice: does NOT inherit from Serializable!
    def to_json(self) -> str:
        return '{"name": "alice"}'

def save(obj: Serializable) -> None:
    print(obj.to_json())

save(User())                            # Type-checks cleanly!
```

---

## 5. Type Narrowing (`isinstance`, `assert`, `TypeGuard`)

Type checkers narrow union types automatically inside control flow:

```python
def process(val: int | str | None) -> int:
    if val is None:
        return 0
    if isinstance(val, int):
        return val * 2                  # checker knows `val` is `int` here
    return len(val)                     # checker knows `val` is `str` here
```

- Use `typing.cast(T, x)` only as a last resort when *you* know a type that the checker cannot infer (it does nothing at runtime).
