# 08. Python OOP, Dataclasses & Modules

> **C++ Mental Model:** Python classes are dynamic (`self` is passed explicitly like `this`), everything is public by convention (`_name` means internal), and `@dataclass` gives you the clean ergonomics of a C++ `struct` without writing boilerplate `__init__`, `__repr__`, or `__eq__`.

---

## 1. Classes & `self`

```python
class Node:
    # Class attribute (shared across ALL instances — like C++ `static` member!)
    kind = "graph_node"

    def __init__(self, id: int, weight: int = 0) -> None:
        # Instance attributes (unique per object)
        self.id = id
        self.weight = weight
        self._visited = False       # single underscore = "private by convention"

    def mark(self) -> None:
        self._visited = True

    def __repr__(self) -> str:      # developer-friendly string (like debug print)
        return f"Node(id={self.id}, weight={self.weight})"

u = Node(1, 10)
u.mark()
print(u)                            # Node(id=1, weight=10)
```

> **Trap:** Never put a **mutable** object (like `edges = []`) as a class attribute unless you truly want all instances to share one list! Always initialize mutable fields inside `self.edges = []` in `__init__`.

---

## 2. Essential Dunder (Magic) Methods

| Method | Triggered By | Purpose |
|---|---|---|
| `__init__(self, ...)` | `MyClass(...)` | Constructor |
| `__repr__(self)` | `repr(x)`, debugger, `print` fallback | Unambiguous representation |
| `__str__(self)` | `str(x)`, `print(x)`, f-strings | Human-readable display |
| `__eq__(self, other)` | `a == b` | Value equality |
| `__lt__(self, other)` | `a < b`, `.sort()`, `heapq` | Ordering comparison |
| `__len__(self)` | `len(x)` | Container size |
| `__getitem__(self, k)` | `x[k]` | Indexing / slicing |
| `__hash__(self)` | `set` / `dict` key | Must match `__eq__` (if `a == b`, `hash(a) == hash(b)`) |

---

## 3. Inheritance, Properties & Class/Static Methods

```python
class Animal:
    def __init__(self, name: str) -> None:
        self.name = name

    def speak(self) -> str:
        return "..."

class Dog(Animal):
    def __init__(self, name: str, breed: str) -> None:
        super().__init__(name)          # call parent constructor
        self.breed = breed

    def speak(self) -> str:
        return "Woof!"
```

- **`@property`:** Expose a method as a read-only (or validated) attribute without changing caller syntax (`rect.area` instead of `rect.area()`).
- **`@staticmethod`:** Helper function living on the class namespace (no `self` or `cls`).
- **`@classmethod`:** Receives `cls` instead of `self` — commonly used for alternative constructors (e.g., `Date.from_string("2026-12-15")`).

---

## 4. `@dataclass` (Modern Python Structs)

Auto-generates `__init__`, `__repr__`, and `__eq__` (and optionally `<` ordering or immutability):

```python
from dataclasses import dataclass, field

@dataclass(order=True)
class Edge:
    weight: int                     # first field is used first in ordering!
    to: int
    tags: list[str] = field(default_factory=list, compare=False)

e1 = Edge(5, 2)
e2 = Edge(3, 4)
print(e2 < e1)                      # True (3 < 5)
```

- Use `field(default_factory=list)` for mutable defaults (avoids the shared-list bug!).
- `@dataclass(frozen=True)` makes instances immutable and hashable (can go in `set` / `dict` keys).
- `@dataclass(slots=True)` (Python 3.10+) reduces per-object memory and speeds up attribute access.

---

## 5. Modules, Packages & `__main__`

- Every `.py` file is a **module**; a folder with `__init__.py` (or namespace dir) is a **package**.
- Import styles:
  ```python
  import math                       # math.gcd(a, b)
  from math import gcd, isqrt       # gcd(a, b)
  import collections as col         # alias
  ```
  > Avoid `from module import *` — it pollutes the namespace and hides where names come from.

### The Entrypoint Guard

Code at module top-level runs **even when another file `import`s it**. Always guard script execution:

```python
def main() -> None:
    print("Running directly")

if __name__ == "__main__":
    main()
```

### Quick Environment Rule (SWE)

Always isolate project dependencies using a virtual environment instead of installing globally:

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install <package>
```
