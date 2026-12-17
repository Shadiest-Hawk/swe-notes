# 13. Testing (`pytest`) & Modern Python SWE Tooling

> **C++ Mental Model:** `pytest` requires zero test-class boilerplate (unlike `unittest` or GoogleTest `TEST(Suite, Name)` macros) — plain functions starting with `test_` and plain `assert` statements give rich diff output automatically.

---

## 1. `pytest` Essentials

Install in your `.venv`: `pip install pytest` (or `uv add --dev pytest`), then run `pytest` (discovers `test_*.py` / `*_test.py` files automatically).

```python
# test_math_utils.py
import pytest

def div(a: int, b: int) -> int:
    if b == 0:
        raise ValueError("division by zero")
    return a // b

def test_div_basic() -> None:
    assert div(10, 3) == 3

def test_div_zero_raises() -> None:
    with pytest.raises(ValueError, match="zero"):
        div(10, 0)
```

### `@pytest.mark.parametrize` (Table-Driven Tests)

Test multiple input/expected pairs cleanly without writing loops inside tests:

```python
@pytest.mark.parametrize("n, expected", [
    (1, "First"),
    (3, "Second"),
    (5, "First"),
    (6, "Second"),
])
def test_game_with_integers(n: int, expected: str) -> None:
    assert ("First" if n % 3 else "Second") == expected
```

---

## 2. Fixtures, `tmp_path` & `monkeypatch`

**Fixtures** provide reusable setup/teardown (injected by parameter name!):

```python
from pathlib import Path
import pytest

@pytest.fixture
def sample_adj() -> dict[int, list[int]]:
    return {0: [1, 2], 1: [2], 2: []}

def test_graph_size(sample_adj: dict[int, list[int]]) -> None:
    assert len(sample_adj) == 3

# Built-in `tmp_path`: temporary directory auto-cleaned after test
def test_file_write(tmp_path: Path) -> None:
    p = tmp_path / "out.txt"
    p.write_text("ok")
    assert p.read_text() == "ok"

# Built-in `monkeypatch`: override env vars or attributes safely for one test
def test_env(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("APP_ENV", "test")
    ...
```

---

## 3. Modern Python SWE Stack (Quick Reference)

| Concern | Legacy Tools | Modern Standard | Notes |
|---|---|---|---|
| **Env & Packages** | `pip` + `venv` + `requirements.txt` | **`uv`** (or `pip` + `venv`) | `uv` is Rust-based, 10–100x faster, manages Python versions + lockfiles (`uv.lock`) |
| **Project Config** | `setup.py` / `setup.cfg` | **`pyproject.toml`** | Single standard config file for deps, `pytest`, `ruff`, `mypy` |
| **Lint & Format** | `flake8` + `black` + `isort` | **`ruff`** | Rust-based all-in-one linter + formatter (`ruff check`, `ruff format`) |
| **Type Checking** | runtime guessing | **`pyright` / `mypy`** | Enforces type hints statically |
| **Testing** | `unittest` | **`pytest`** | Standard across Python projects |

### Minimal `pyproject.toml` Example

```toml
[project]
name = "my-app"
version = "0.1.0"
requires-python = ">=3.12"
dependencies = []

[tool.pytest.ini_options]
testpaths = ["tests"]

[tool.ruff]
line-length = 100
```
