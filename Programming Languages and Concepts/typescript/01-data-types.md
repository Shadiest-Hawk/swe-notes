# 01. TypeScript (and JavaScript) Data Types & Variables

> **JS vs. TS Mental Model:** TypeScript **is** JavaScript at runtime, with **compile-time static types** layered on top (types are stripped when compiled/executed). Every runtime rule below applies identically to JavaScript.

---

## 1. Variables & Type Annotations

```ts
const MOD: number = 1_000_000_007;   // cannot reassign binding (use by default)
let count: number = 0;               // mutable binding
let inferred = 42;                   // TS infers type `number` automatically
```

- **Prefer `const` by default**, use `let` only when you reassign the variable. **Never use `var`** (legacy function-scoping & hoisting bugs).
- **`const` on objects/arrays** locks the *reference*, not the contents (like `int* const ptr` in C++):
  ```ts
  const arr: number[] = [1, 2];
  arr.push(3);        // OK — mutating the array object
  // arr = [4, 5];    // Compile Error — cannot reassign `const`
  ```

---

## 2. Primitive Types

### A. `number` — Always 64-Bit Float (`double` / `f64`)

JavaScript/TypeScript has **no `int` vs `double` split** for `number`: every `number` is a 64-bit IEEE-754 float.

```ts
const a = 42;
const pi = 3.14159;
const inf = Infinity;
const negInf = -Infinity;
const notANum = NaN;                 // check with Number.isNaN(x), NOT x === NaN
```

#### Critical CP Gotchas for `number`

1. **53-bit Integer Precision Limit (`Number.MAX_SAFE_INTEGER`):**
   Exact integers only work up to $2^{53} - 1 = 9,007,199,254,740,991 \approx 9 \times 10^{15}$ (smaller than C++ `long long`!).
   ```ts
   9007199254740992 === 9007199254740993   // true! Silent precision loss!
   ```
   Multiplying two `1e9` numbers gives `1e18` > $2^{53}-1$, which **loses precision** in `(a * b) % MOD`! Use `bigint` for 64-bit integer arithmetic.
2. **Division `/` Always Produces a Float:**
   ```ts
   5 / 2                  // 2.5
   Math.trunc(-5 / 2)     // -2 (truncates toward 0, matches C++ integer division)
   Math.floor(-5 / 2)     // -3 (floors toward -infinity)
   (5 / 2) | 0            // 2  (bitwise OR trick: ONLY valid for signed 32-bit ints [-2^31, 2^31-1]!)
   ```
3. **Negative Modulo (matches C++):**
   `-1 % 5 === -1`. For non-negative modulo: `((x % MOD) + MOD) % MOD`.

### B. `bigint` — Arbitrary-Precision Integers

Whenever values exceed $9 \times 10^{15}$ (C++ `long long` / `i128` range), use `bigint` (literal suffix `n`).

```ts
const mod = 1_000_000_007n;
const big = 10n ** 18n;
const fromNum = BigInt(42);

// Division on bigint truncates toward 0 (like C++!)
const q = -5n / 2n;                  // -2n
```

- **No implicit mixing with `number`:** `10n + 5` is a TypeError/compile error. Convert explicitly with `BigInt(n)` or `Number(b)`.

### C. `string`

Immutable UTF-16 sequence (no separate `char` type).

```ts
const s: string = "codeforces";
const ch = s[0];                     // "c" (still a string, length 1)
const code = s.charCodeAt(0);        // 99
const fromCode = String.fromCharCode(99); // "c"

// Template literals (like Python f-strings)
const x = 3.14159;
const msg = `x = ${x.toFixed(2)}, len = ${s.length}`;
```

### D. `boolean` & Equality (`===` vs `==`)

- Values: `true`, `false`. Logical operators: `&&`, `||`, `!` (same as C++).
- **ALWAYS use `===` and `!==`** (strict equality, checks value + type). `==` performs weird type coercion (`0 == ""` is `true`, `null == undefined` is `true`).
- **Falsy values:** `false`, `0`, `-0`, `0n`, `""`, `null`, `undefined`, `NaN`.
- **Truthy trap vs Python:** Empty array `[]` and empty object `{}` are **TRUTHY** in JS/TS! (`if ([])` runs!).

### E. `undefined` vs `null`

| Value | Meaning | Typical Use |
|---|---|---|
| `undefined` | Value not assigned / missing key / default return | Uninitialized `let x;`, optional params `fn(a?: number)` |
| `null` | Explicitly empty / "no value" | Intentional absence: `let head: Node | null = null;` |

### F. `symbol`

Unique, immutable identifier (`Symbol("id")`), mostly used for unique object property keys in libraries.

---

## 3. TypeScript-Only Type System Basics

These exist only at compile time to catch bugs before running:

```ts
// Union types & Literal types
let id: number | string = 101;
let verdict: "YES" | "NO" = "YES";

// Type alias
type Point = [number, number];
type AdjList = number[][];

// Special TS types
let safe: unknown = JSON.parse("{}"); // must narrow type before using (preferred over `any`)
let unsafe: any = 123;                // disables type checking (avoid!)
function log(s: string): void {}      // returns nothing (like C++ void)
function fail(): never { throw new Error("boom"); } // never returns
```

---

## 4. Core Reference Types (Quick Overview)

| TS / JS Type | C++ Equivalent | Example | Gotcha |
|---|---|---|---|
| `T[]` / `Array<T>` | `std::vector<T>` | `const a: number[] = [];` | `const b = a` aliases; use `[...a]` to shallow copy |
| `Int32Array`, `BigInt64Array` | `std::vector<int32_t>` / `int64_t` | `new Int32Array(n)` | Fixed-size, contiguous, zero-initialized, **much faster** for CP! |
| `[A, B]` (Tuple) | `std::pair<A, B>` | `const p: [number, number] = [1, 2];` | Fixed-length typed array at compile time |
| `Map<K, V>` | `std::unordered_map<K, V>` | `new Map<number, number>()` | Preserves insertion order; allows non-string keys! |
| `Set<T>` | `std::unordered_set<T>` | `new Set<number>()` | Preserves insertion order; check `.has(x)` |
| `Record<string, V>` / `{}` | string-keyed map / struct | `const freq: Record<string, number> = {};` | Keys are always strings (or symbols), NOT numbers |

```ts
// 2D array initialization (n rows x m cols) — CORRECT vs WRONG
const grid: number[][] = Array.from({ length: n }, () => Array(m).fill(0));
// WRONG: Array(n).fill(Array(m).fill(0)) -> all rows share the SAME inner array!

// Default sorting trap in JS/TS!
const nums = [10, 2, 1];
nums.sort();                         // [1, 10, 2] !! Sorts LEXICOGRAPHICALLY as strings!
nums.sort((a, b) => a - b);          // [1, 2, 10]   Numeric sort requires comparator
```

---

## 5. Type Conversions (Casting)

| Conversion | Syntax | Notes |
|---|---|---|
| To `number` | `Number("42")`, `parseInt("42", 10)`, `+"42"` | `Number("")` is `0`! Always pass radix `10` to `parseInt` |
| To `bigint` | `BigInt("12345678901234567890")`, `BigInt(n)` | Throws on non-integers or floats |
| To `string` | `String(42)`, `(42).toString()`, `` `${42}` `` | `(42).toString(2)` converts to binary string |
| To `boolean` | `Boolean(x)` or `!!x` | `Boolean("false")` is `true` |
| TS type assertion | `val as number` | **Compile-time only** — does NOT convert runtime data! |

---

## 6. Quick C++ -> TypeScript Type Mapping

| C++ | TypeScript | Notes |
|---|---|---|
| `int` (32-bit) | `number` (or `Int32Array` for arrays) | Exact up to $2^{53} - 1$ |
| `long long` / `__int128` | `bigint` | Use `n` suffix (`10n ** 18n`) |
| `double` | `number` | 64-bit IEEE-754 float |
| `bool` | `boolean` | `true` / `false` |
| `char` | `string` (length 1) | `charCodeAt` / `fromCharCode` |
| `std::string` | `string` | Immutable UTF-16 |
| `std::vector<T>` | `T[]` (or `Int32Array` / `Float64Array`) | Dynamic array |
| `std::pair<A, B>` | `[A, B]` | Tuple type |
| `std::unordered_map<K, V>` | `Map<K, V>` | Prefer `Map` over `{}` for dynamic keys |
| `std::unordered_set<T>` | `Set<T>` | Hash set |
| `nullptr` / `std::nullopt` | `null` / `undefined` | `T \| null` or `T \| undefined` |
