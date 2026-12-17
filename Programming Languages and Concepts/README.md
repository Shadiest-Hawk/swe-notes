# Programming Languages & Concepts

Gradual, from-basics-up syntax and idiom notes for **Python**, **TypeScript** (covering JavaScript runtime semantics + static TS types), and **Rust**, written with a **C++20 / Competitive Programming** mental model as a reference baseline.

---

## Language Tracks

| Language | Focus | Runtime / Compiler Notes |
|---|---|---|
| [Python](./python/) | Dynamic scripting, concise algorithms, big-integer math | CPython (`python3`) — arbitrary-precision `int`, indentation-scoped |
| [TypeScript](./typescript/) | JS runtime + compile-time type safety (web, Node, scripts) | Node 22+ (`node file.ts`), Bun (`bun file.ts`), or `tsc` |
| [Rust](./rust/) | Systems & zero-cost abstractions, memory safety without GC | `rustc` / `cargo` — strict static typing, ownership & borrowing |

---

## Curriculum Roadmap (Gradual Progression)

Each language folder follows the same numbered progression so you can learn side-by-side:

| # | Module | Python | TypeScript | Rust |
|---|---|---|---|---|
| 01 | Data Types & Variables | [01-data-types.md](./python/01-data-types.md) | [01-data-types.md](./typescript/01-data-types.md) | [01-data-types.md](./rust/01-data-types.md) |
| 02 | Input & Output (Standard + Fast CP I/O) | [02-input-and-output.md](./python/02-input-and-output.md) | [02-input-and-output.md](./typescript/02-input-and-output.md) | [02-input-and-output.md](./rust/02-input-and-output.md) |
| 03 | Operators, Control Flow & Loops | [03-operators-and-control-flow.md](./python/03-operators-and-control-flow.md) | *Pending* | *Pending* |
| 04 | Functions, Scope & Recursion | [04-functions-and-scope.md](./python/04-functions-and-scope.md) | *Pending* | *Pending* |
| 05 | Strings & Core Collections (`list`, `tuple`, `set`, `dict`) | [05-strings-and-collections.md](./python/05-strings-and-collections.md) | *Pending* | *Pending* |
| 06 | Comprehensions, Iterators & Generators | [06-comprehensions-iterators-and-generators.md](./python/06-comprehensions-iterators-and-generators.md) | *Pending* | *Pending* |
| 07 | Error Handling, Context Managers & Files | [07-error-handling-and-files.md](./python/07-error-handling-and-files.md) | *Pending* | *Pending* |
| 08 | OOP, Dataclasses & Modules | [08-oop-classes-and-modules.md](./python/08-oop-classes-and-modules.md) | *Pending* | *Pending* |
| 09 | Stdlib Power Tools (`collections`, `heapq`, `bisect`, `itertools`) | [09-stdlib-for-cp-and-swe.md](./python/09-stdlib-for-cp-and-swe.md) | *Pending* | *Pending* |
| 10 | Advanced Typing, Protocols & Generics | [10-advanced-typing-and-generics.md](./python/10-advanced-typing-and-generics.md) | — | — |
| 11 | Closures & Decorators | [11-decorators-and-closures.md](./python/11-decorators-and-closures.md) | — | — |
| 12 | Concurrency (`asyncio`, Threads, Processes) | [12-concurrency-async-and-threads.md](./python/12-concurrency-async-and-threads.md) | — | — |
| 13 | Testing (`pytest`) & Modern Tooling (`uv`, `ruff`) | [13-testing-with-pytest-and-tooling.md](./python/13-testing-with-pytest-and-tooling.md) | — | — |
| 14 | Codeforces C++ $\to$ Python Translations | [14-codeforces-cpp-to-python.md](./python/14-codeforces-cpp-to-python.md) | — | — |
