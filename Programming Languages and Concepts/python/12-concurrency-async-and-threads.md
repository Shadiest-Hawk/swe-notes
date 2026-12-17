# 12. Concurrency: `asyncio`, Threads & Multiprocessing

> **C++ Mental Model:** Unlike C++ `std::thread`, standard CPython has the **GIL (Global Interpreter Lock)** — only one thread executes Python bytecode at a time per process. Choosing the right tool depends on whether your task is **I/O-bound** or **CPU-bound**.

---

## 1. Which Concurrency Model to Pick?

| Workload Type | Bottleneck | Best Python Tool | Why |
|---|---|---|---|
| **I/O-bound (high concurrency)** | Network requests, DB queries, sockets | `asyncio` | Single-threaded event loop; handles 10k+ tasks with minimal RAM |
| **I/O-bound (blocking libraries)** | Sync SDKs, disk/HTTP libs without `async` | `ThreadPoolExecutor` | C I/O syscalls release the GIL while waiting |
| **CPU-bound** | Heavy loops, crunching, parsing | `ProcessPoolExecutor` | Separate OS processes bypass the GIL across CPU cores |

*(Note: Python 3.13/3.14 also introduced optional free-threaded builds `--disable-gil` / `python3.14t`, though standard builds still use the GIL by default.)*

---

## 2. `asyncio` — Cooperative Multitasking

- `async def` defines a **coroutine function** (calling it returns a coroutine object; it does **not** run until `await`ed).
- `await` yields control back to the event loop while waiting on I/O.
- **Golden Rule:** Never call blocking `time.sleep()` or sync `requests.get()` inside `async def` — it freezes the entire event loop! Use `await asyncio.sleep(...)` and async clients (e.g., `httpx`).

```python
import asyncio

async def fetch(id: int) -> str:
    await asyncio.sleep(0.2)            # non-blocking wait
    return f"item-{id}"

async def main() -> None:
    # Run concurrently with TaskGroup (Python 3.11+ — structured concurrency, auto-cancels on error!)
    async with asyncio.TaskGroup() as tg:
        tasks = [tg.create_task(fetch(i)) for i in range(5)]
    results = [t.result() for t in tasks]
    print(results)

    # Or gather (returns list directly; `return_exceptions=True` avoids failing fast)
    # results = await asyncio.gather(*(fetch(i) for i in range(5)))

asyncio.run(main())
```

### Rate Limiting & Timeouts

```python
sem = asyncio.Semaphore(10)             # max 10 concurrent operations

async def limited_fetch(id: int) -> str:
    async with sem:
        return await asyncio.wait_for(fetch(id), timeout=2.0)
```

---

## 3. `concurrent.futures` — Thread & Process Pools

Both share the exact same clean API (`submit`, `map`, `as_completed`), so switching between threads and processes is a one-line change:

```python
from concurrent.futures import ThreadPoolExecutor, ProcessPoolExecutor, as_completed

def square(x: int) -> int:
    return x * x

# 1. Threads (for blocking I/O)
with ThreadPoolExecutor(max_workers=8) as pool:
    results = list(pool.map(square, [1, 2, 3, 4]))

# 2. Processes (for CPU-bound work across cores — MUST live under `if __name__ == "__main__":`!)
if __name__ == "__main__":
    with ProcessPoolExecutor() as pool:
        futures = [pool.submit(square, x) for x in range(10)]
        for fut in as_completed(futures):
            print(fut.result())
```

> **Multiprocessing Gotcha:** Arguments and return values sent to `ProcessPoolExecutor` must be **picklable** (top-level functions/classes, no local `lambda`s or nested functions). Always guard process creation with `if __name__ == "__main__":`.
