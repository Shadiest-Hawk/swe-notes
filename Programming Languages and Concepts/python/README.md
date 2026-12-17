# Python Notes

Gradual, from-basics-up Python 3 notes tailored to a **C++20 / Competitive Programming** mental model.

## Modules

| # | Module | Key Topics | Status |
|---|---|---|---|
| 01 | [Data Types & Variables](./01-data-types.md) | Dynamic binding, mutability, arbitrary `int`, `/` vs `//` & `%`, `bool`/`None`, `str`, containers | Done |
| 02 | [Input & Output](./02-input-and-output.md) | `input()`/`print()`, `sys.stdin.readline`, fast `sys.stdin.buffer` token reader, `sys.stdout.write`, grids | Done |
| 03 | [Operators & Control Flow](./03-operators-and-control-flow.md) | Arithmetic/bitwise (`~x`), chained comparisons, `is` vs `==`, `:=`, `if/elif/match`, `range`/`enumerate`/`zip`, `for...else` | Done |
| 04 | [Functions, Scope & Recursion](./04-functions-and-scope.md) | `def`, mutable default trap, `*args`/`**kwargs`, LEGB (`global`/`nonlocal`), `lambda`, `setrecursionlimit`, `@cache` | Done |
| 05 | [Strings & Core Collections](./05-strings-and-collections.md) | `str` slicing/methods, `list` complexity & sorting, `tuple`, `set`/`frozenset`, `dict`, CP anti-hash XOR | Done |
| 06 | [Comprehensions, Iterators & Generators](./06-comprehensions-iterators-and-generators.md) | List/set/dict comprehensions, one-shot iterators, `any`/`all`/`min`/`max`, `yield`, `*`/`**` unpacking | Done |
| 07 | [Error Handling, Context Managers & Files](./07-error-handling-and-files.md) | `try/except/else/finally`, `raise`, `assert`, `with` (RAII), `open()`, `pathlib.Path` | Done |
| 08 | [OOP, Dataclasses & Modules](./08-oop-classes-and-modules.md) | `class`/`self`, dunders, inheritance/`super()`, `@property`, `@dataclass`, `if __name__ == "__main__":`, `venv` | Done |
| 09 | [Stdlib Power Tools (CP & SWE)](./09-stdlib-for-cp-and-swe.md) | `deque`/`Counter`/`defaultdict`, `heapq`, `bisect`, `math.isqrt`/`comb`, `itertools`, `functools` | Done |
| 10 | [Advanced Typing, Protocols & Generics](./10-advanced-typing-and-generics.md) | `|` unions, `Literal`, `Callable`, `TypedDict`, Python 3.12+ `[T]` generics, `Protocol`, type narrowing | Done |
| 11 | [Closures & Decorators](./11-decorators-and-closures.md) | Closures, late-binding gotcha, `@functools.wraps`, `ParamSpec`, parameterized decorators, `@contextmanager` | Done |
| 12 | [Concurrency: `asyncio`, Threads & Processes](./12-concurrency-async-and-threads.md) | GIL tradeoffs, `asyncio.TaskGroup`/`Semaphore`/`wait_for`, `ThreadPoolExecutor`, `ProcessPoolExecutor` | Done |
| 13 | [Testing (`pytest`) & Modern Tooling](./13-testing-with-pytest-and-tooling.md) | `pytest` assertions & `raises`, `@pytest.mark.parametrize`, fixtures, `tmp_path`/`monkeypatch`, `uv`/`ruff`/`pyproject.toml` | Done |
| 14 | [Codeforces C++ $\to$ Python Translations](./14-codeforces-cpp-to-python.md) | 5 Problem Set translations: Math, DP, Binary Search, 2xN BFS, Iterative Kosaraju SCC | Done |
