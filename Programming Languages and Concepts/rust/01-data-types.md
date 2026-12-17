# 01. Rust Data Types & Variables

> **C++ Mental Model:** Rust has C++-level zero-cost abstractions and static typing, but flips the defaults: variables are **immutable by default**, integer overflow **panics in debug**, there is **no implicit numeric casting**, and strings distinguish owned (`String`) vs borrowed (`&str`) UTF-8.

---

## 1. Variables, Mutability, Constants & Shadowing

```rust
let x = 5;                  // immutable by default (like `const int x = 5;` in C++)
// x = 6;                   // Compile Error!

let mut y = 5;              // mutable binding
y = 6;                      // OK

const MOD: i64 = 1_000_000_007; // compile-time constant; explicit type REQUIRED
```

### Shadowing (Unique to Rust)

Re-declaring `let` with the same name creates a *new* variable (and can even change the type!):

```rust
let n = "42";               // &str
let n: usize = n.parse().unwrap(); // shadows `n` as `usize`
```

---

## 2. Scalar Types

### A. Integers

| Signed | Unsigned | C++ Equivalent | Notes |
|---|---|---|---|
| `i8`, `i16` | `u8`, `u16` | `int8_t`, `uint8_t`, ... | `u8` is used for raw ASCII bytes (`b'a'`) |
| `i32` | `u32` | `int32_t`, `uint32_t` | **`i32` is the default** for integer literals (`let x = 5;`) |
| `i64` | `u64` | `long long`, `unsigned long long` | Standard 64-bit integer for CP |
| `i128` | `u128` | `__int128`, `unsigned __int128` | Built-in 128-bit integer! |
| `isize` | `usize` | `ptrdiff_t`, `size_t` | Pointer-sized (64-bit on 64-bit OS). **All array/`Vec` indices MUST be `usize`.** |

Type suffix on literals: `let a = 1_000_000_000_i64;` or `let a: i64 = 1_000_000_000;`.

#### Integer Gotchas vs. C++

1. **Overflow Behavior:**
   - **Debug build (`cargo run`):** panics (crashes with error) on overflow!
   - **Release build (`cargo run --release` / Codeforces):** wraps around (two's complement).
   - Explicit methods when overflow is intentional or checked: `a.wrapping_add(b)`, `a.checked_add(b)` (`Option`), `a.saturating_add(b)`.
2. **Division & Modulo:**
   - `-5 / 2 == -2` (truncates toward `0`, same as C++).
   - `-1 % 5 == -1` (same as C++). For non-negative CP modulo, use **`.rem_euclid(m)`**:
     `(-1_i64).rem_euclid(5)` $\to$ `4`.

### B. Floating-Point (`f32`, `f64`)

- `f64` (default, 64-bit IEEE-754, C++ `double`) and `f32` (C++ `float`).
- Float literals require a decimal point or type annotation: `let x: f64 = 5.0;` (`let x: f64 = 5;` is a compile error!).
- Constants: `f64::INFINITY`, `f64::NEG_INFINITY`, `f64::NAN`, `f64::EPSILON`.

### C. Boolean (`bool`)

- Values: `true`, `false` (1 byte).
- **No implicit truthiness:** `if n { ... }` does NOT compile when `n` is an integer. Write `if n != 0 { ... }`.

### D. Character (`char`)

- **4 bytes (Unicode Scalar Value)**, NOT 1 byte like C++ `char`!
- Single quotes: `let c: char = 'a';`, `let emoji: char = '🦀';`.
- For 1-byte ASCII characters (fast CP grids/strings), use `u8` byte literals: `b'a'`, `b'0'`, `b'<'`.

### E. Unit Type (`()`)

Empty tuple `()`, equivalent to `void` in C++. Functions without an explicit return type return `()`.

---

## 3. Strings: `String` vs. `&str`

| Type | C++ Equivalent | Ownership | Where It Lives |
|---|---|---|---|
| `&str` | `std::string_view` | Borrowed immutable slice | Pointer + length (points to binary literal, stack, or heap) |
| `String` | `std::string` | Owned, growable, heap-allocated | Heap UTF-8 buffer |

```rust
let literal: &str = "hello";               // &'static str
let mut s: String = String::from("hello"); // owned heap String
s.push_str(" world");
let slice: &str = &s[0..5];                // borrow slice (&str)
```

### Critical CP Gotcha: No `s[i]` Indexing!

Because Rust strings are guaranteed valid UTF-8 (1–4 bytes per char), `s[i]` is a **compile error**.

For ASCII competitive programming problems, convert to bytes `&[u8]` (or `Vec<u8>`) for $O(1)$ indexing:

```rust
let s = String::from("<><<");
let bytes: &[u8] = s.as_bytes();
if bytes[0] == b'<' { /* O(1) byte comparison */ }

// Or for Unicode characters (O(N)):
let chars: Vec<char> = s.chars().collect();
```

---

## 4. Compound & Core Collection Types (Quick Overview)

| Type | C++ Equivalent | Example | Notes |
|---|---|---|---|
| Tuple `(A, B)` | `std::pair<A, B>` | `let p = (1, "hi");` | Access with `p.0`, `p.1`; destructure `let (a, b) = p;` |
| Array `[T; N]` | `std::array<T, N>` | `let a = [0_i32; 5];` | Fixed compile-time size `N`, stack-allocated |
| Slice `&[T]` | `std::span<T>` | `let sub = &a[1..3];` | Borrowed view into an array or `Vec` |
| `Vec<T>` | `std::vector<T>` | `let mut v = vec![0; n];` | Heap dynamic array; 2D: `vec![vec![0; m]; n]` |
| `Option<T>` | `std::optional<T>` | `Some(5)`, `None` | Replaces `null`/`nullptr` safely at compile time |
| `Result<T, E>` | `std::expected<T, E>` | `Ok(val)`, `Err(e)` | Used for recoverable errors (like `.parse()`) |

> **Note:** In Rust, `let b = a;` on heap types like `Vec` or `String` **moves** ownership (unlike Python/TS aliasing or C++ deep copy). Use `a.clone()` if you actually want a separate copy, or `&a` to borrow. (Scalar `Copy` types like `i32`, `f64`, `bool`, `char` copy automatically.)

---

## 5. Type Conversions (No Implicit Coercion!)

Rust **never** implicitly converts between numeric types (not even `i32` $\to$ `i64` or `i32` $\to$ `usize`).

| Conversion | Syntax | Notes |
|---|---|---|
| Primitive cast (`as`) | `x as i64`, `i as usize`, `c as u8` | Truncates/wraps if narrowing; safe for widening |
| Lossless widening | `i64::from(x_i32)` | Compile-time guaranteed not to lose data |
| String $\to$ Number | `s.trim().parse::<i64>().unwrap()` | Returns `Result`; use turbofish `::<T>` or type annotation on `let` |
| Number $\to$ String | `x.to_string()`, `format!("{x}")` | |
| ASCII byte $\leftrightarrow$ digit | `(b - b'0') as usize`, `(d as u8 + b'0')` | Clean idiomatic ASCII digit math |

---

## 6. Quick C++ -> Rust Type Mapping

| C++ | Rust | Notes |
|---|---|---|
| `int` (`int32_t`) | `i32` | Default integer literal type |
| `long long` (`int64_t`) | `i64` | |
| `__int128` | `i128` | Built-in! |
| `size_t` | `usize` | Required for all indexing |
| `double` | `f64` | Default float literal type |
| `bool` | `bool` | No implicit int conversion |
| `char` (1 byte ASCII) | `u8` (`b'a'`) | Rust `char` is 4-byte Unicode |
| `std::string` | `String` | Owned UTF-8 |
| `std::string_view` | `&str` | Borrowed string slice |
| `std::vector<T>` | `Vec<T>` | `vec![val; n]` |
| `std::array<T, N>` | `[T; N]` | `[val; N]` |
| `std::pair<A, B>` | `(A, B)` | `(a, b)` |
| `std::optional<T>` | `Option<T>` | `Some(x)` / `None` |
