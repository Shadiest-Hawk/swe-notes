# 02. Rust Input & Output

> **C++ Mental Model:** `println!` is convenient for small scripts, but like un-untied `cout << endl`, it locks and flushes `stdout` frequently. For competitive programming ($N \ge 10^5$), combine `io::stdin().read_to_string` (or a `BufRead` scanner) with `BufWriter::new(io::stdout().lock())`.

---

## 1. Output Macros: `print!`, `println!`, `eprintln!`, `dbg!`

Notice the `!` — these are **macros**, not regular functions.

```rust
println!("Hello, World!");                // prints with '\n'
print!("No newline ");

let x = 42;
let y = 3.14159265;
println!("x = {}, y = {:.4}", x, y);      // positional formatting
println!("x = {x}, y = {y:.4}");          // inline variable capture (Rust 1.58+)

// Debug printing (like a built-in C++ dbg! macro!)
let v = vec![1, 2, 3];
println!("{:?}", v);                      // [1, 2, 3]       (Debug trait)
println!("{:#?}", v);                     // pretty-printed multi-line
eprintln!("Error or debug to stderr");    // writes to stderr
dbg!(&v);                                 // prints [file:line] &v = [1, 2, 3] to stderr
```

> **`dbg!` ownership tip:** `dbg!(v)` *moves* `v` unless `v` is `Copy` or you pass a reference `dbg!(&v)`! Always pass `&v` for `Vec`/`String`.

---

## 2. Standard Input: `std::io::stdin` (Line-by-Line Basics)

Good for interactive CLI programs:

```rust
use std::io;

fn main() {
    let mut line = String::new();
    io::stdin().read_line(&mut line).unwrap(); // appends to `line`, includes '\n'!

    let n: i64 = line.trim().parse().unwrap();

    // Reading a line of space-separated integers into Vec<i64>
    line.clear();                              // MUST clear before reusing `line`!
    io::stdin().read_line(&mut line).unwrap();
    let arr: Vec<i64> = line
        .split_whitespace()
        .map(|s| s.parse::<i64>().unwrap())
        .collect();

    println!("n = {n}, arr = {arr:?}");
}
```

> **Gotcha:** `read_line` **appends** to the `String` buffer instead of overwriting it. Always call `line.clear()` or create a fresh `String::new()` on each read!

---

## 3. Fast I/O for Competitive Programming

### Method A: Read All Stdin + `BufWriter` (Cleanest & Very Fast)

Reads entire `stdin` into a single `String`, splits tokens lazily with `split_ascii_whitespace()`, and buffers all output in `BufWriter`:

```rust
use std::io::{self, BufWriter, Read, Write};

fn main() {
    let mut input = String::new();
    io::stdin().read_to_string(&mut input).unwrap();
    let mut it = input.split_ascii_whitespace();

    let stdout = io::stdout();
    let mut out = BufWriter::new(stdout.lock());

    let Some(first) = it.next() else { return; };
    let t: usize = first.parse().unwrap();

    for _ in 0..t {
        let n: usize = it.next().unwrap().parse().unwrap();
        let mut sum: i64 = 0;
        for _ in 0..n {
            let x: i64 = it.next().unwrap().parse().unwrap();
            sum += x;
        }
        writeln!(out, "{sum}").unwrap();
    }
}
```

- `BufWriter` automatically flushes when `out` goes out of scope at the end of `main` (call `out.flush().unwrap()` if needed earlier, e.g., in interactive problems).
- `split_ascii_whitespace()` is faster than `split_whitespace()` because CP inputs are ASCII.

### Method B: Reusable `Scanner` Struct (No Full-Input `String` Allocation)

Reads buffered chunks line-by-line via `BufRead`, great when memory is tight or input is huge:

```rust
use std::io::{self, BufRead, BufWriter, Write};

struct Scanner<R: BufRead> {
    reader: R,
    buf: Vec<u8>,
    pos: usize,
}

impl<R: BufRead> Scanner<R> {
    fn new(reader: R) -> Self {
        Self { reader, buf: Vec::new(), pos: 0 }
    }

    fn next<T: std::str::FromStr>(&mut self) -> T {
        loop {
            while self.pos < self.buf.len() && self.buf[self.pos].is_ascii_whitespace() {
                self.pos += 1;
            }
            if self.pos < self.buf.len() {
                let start = self.pos;
                while self.pos < self.buf.len() && !self.buf[self.pos].is_ascii_whitespace() {
                    self.pos += 1;
                }
                let s = std::str::from_utf8(&self.buf[start..self.pos]).unwrap();
                return s.parse().ok().unwrap();
            }
            self.buf.clear();
            self.pos = 0;
            let bytes = self.reader.read_until(b'\n', &mut self.buf).unwrap();
            assert!(bytes > 0, "Unexpected EOF");
        }
    }
}

fn main() {
    let stdin = io::stdin();
    let mut sc = Scanner::new(stdin.lock());
    let stdout = io::stdout();
    let mut out = BufWriter::new(stdout.lock());

    let t: usize = sc.next();
    for _ in 0..t {
        let a: i64 = sc.next();
        let b: i64 = sc.next();
        writeln!(out, "{}", a + b).unwrap();
    }
}
```

---

## 4. Common I/O Patterns

### Reading a 2D Grid as `Vec<Vec<u8>>` (Fast $O(1)$ Indexing)

```rust
let n: usize = it.next().unwrap().parse().unwrap();
let _m: usize = it.next().unwrap().parse().unwrap();

let grid: Vec<Vec<u8>> = (0..n)
    .map(|_| it.next().unwrap().as_bytes().to_vec())
    .collect();

// Check cell in O(1):
if grid[0][0] == b'<' { /* ... */ }
```

### Printing a `Vec<i64>` Space-Separated (No Trailing Space)

```rust
for (i, &x) in ans.iter().enumerate() {
    if i > 0 { write!(out, " ").unwrap(); }
    write!(out, "{x}").unwrap();
}
writeln!(out).unwrap();
```

### Reading Until EOF

```rust
while let Some(tok) = it.next() {
    let x: i64 = tok.parse().unwrap();
    // ...
}
```

### Interactive Problems

Do **not** use `read_to_string`. Use `read_line` + `println!` (which flushes stdout on newline) or `out.flush().unwrap()` after each query:

```rust
writeln!(out, "? {mid}").unwrap();
out.flush().unwrap();
```
