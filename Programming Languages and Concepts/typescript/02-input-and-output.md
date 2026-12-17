# 02. TypeScript (and JavaScript) Input & Output

> **Runtime Note:** Modern Node.js (`v22.18+`, e.g. `node file.ts`) and Bun (`bun file.ts`) execute `.ts` files directly by stripping type annotations. For browser JS, `stdin`/`stdout` don't exist — Node's `fs` and `readline` modules handle terminal I/O.

---

## 1. Output: `console.log` & `process.stdout.write`

```ts
console.log("Hello, World!");                // prints with trailing '\n'
console.log("A", "B", 123);                  // A B 123 (space-separated)

const ans = [10, 20, 30];
console.log(ans.join(" "));                  // 10 20 30
console.log(...ans);                         // 10 20 30

// Formatting
const pi = 3.1415926535;
console.log(pi.toFixed(6));                  // "3.141593"
console.log((42).toString().padStart(5, "0")); // "00042"

// Debug output to stderr (ignored by Online Judges)
console.error("DEBUG:", { ans });
```

### Fast Output (`process.stdout.write`)

Calling `console.log` $10^5$ times in a loop is slow. Instead, push lines into a `string[]` buffer and output once:

```ts
const out: string[] = [];
out.push("Yes");
out.push(String(42));
process.stdout.write(out.join("\n") + "\n");
```

---

## 2. Standard Input in Competitive Programming (Fast Token Reader)

Unlike C++ `cin` or Python `input()`, Node.js has **no blocking single-line `input()` built-in**. For competitive programming and stdin scripts, the cleanest and fastest approach is reading `stdin` (file descriptor `0`) synchronously via `node:fs`.

### Method A: `fs.readFileSync(0, "utf8")` Token Reader (Clean & Fast)

```ts
import * as fs from "node:fs";

function solve(): void {
    const input = fs.readFileSync(0, "utf8").trim();
    if (input.length === 0) return;

    const tokens = input.split(/\s+/);
    let ptr = 0;
    const next = (): string => tokens[ptr++];
    const nextInt = (): number => Number(next());
    const nextBig = (): bigint => BigInt(next());

    const t = nextInt();
    const out: string[] = [];

    for (let tc = 0; tc < t; tc++) {
        const n = nextInt();
        let sum = 0n;
        for (let i = 0; i < n; i++) {
            sum += nextBig();
        }
        out.push(sum.toString());
    }

    process.stdout.write(out.join("\n") + "\n");
}

solve();
```

- `0` is the POSIX file descriptor for `stdin` (cross-platform in Node on Linux/macOS/Windows).
- `.trim().split(/\s+/)` behaves like `cin >> tok`: ignores extra spaces, `\r\n`, and arbitrary newlines.

### Method B: Raw `Buffer` Byte Parser (Ultra-Fast for $N \ge 5 \times 10^5$)

If `split(/\s+/)` creates too many string allocations on huge inputs (e.g., $10^6$ integers), parse bytes directly from `fs.readFileSync(0)` (no regex, no intermediate token strings):

```ts
import * as fs from "node:fs";

const buf = fs.readFileSync(0);
let pos = 0;

function nextInt(): number {
    while (pos < buf.length && buf[pos] <= 32) pos++;
    let sign = 1;
    if (buf[pos] === 45) { // '-'
        sign = -1;
        pos++;
    }
    let res = 0;
    while (pos < buf.length && buf[pos] > 32) {
        res = res * 10 + (buf[pos] - 48);
        pos++;
    }
    return res * sign;
}
```

---

## 3. Interactive Line-by-Line Input (`node:readline/promises`)

Use `readline` when reading interactively from a user or solving interactive problems (where `stdin` hasn't reached EOF yet, so `readFileSync(0)` would block/fail):

```ts
import * as readline from "node:readline/promises";
import { stdin as input, stdout as output } from "node:process";

async function main(): Promise<void> {
    const rl = readline.createInterface({ input, output });

    const name = (await rl.question("Enter name: ")).trim();
    const line = await rl.question("Enter two numbers: ");
    const [a, b] = line.trim().split(/\s+/).map(Number);

    console.log(`Hello ${name}, sum = ${a + b}`);
    rl.close(); // MUST close, otherwise Node hangs waiting for input!
}

main();
```

### Reading Line-by-Line Until EOF (Async Iterator)

```ts
import * as readline from "node:readline";

async function readLines(): Promise<void> {
    const rl = readline.createInterface({ input: process.stdin });
    for await (const line of rl) {
        const trimmed = line.trim();
        if (!trimmed) continue;
        // process trimmed line
    }
}

readLines();
```

---

## 4. Common I/O Patterns

### Reading a 2D Grid

```ts
const n = nextInt();
const m = nextInt();
const grid: string[] = [];
for (let i = 0; i < n; i++) {
    grid.push(next()); // works if grid rows have no internal spaces
}
```

### Line-Preserving Input (When Spaces Inside Strings Matter)

If a line contains spaces (e.g., `"hello world"`), split by newline instead of `/\s+/`:

```ts
import * as fs from "node:fs";

const lines = fs.readFileSync(0, "utf8").split(/\r?\n/);
const n = Number(lines[0]);
const sentence = lines[1];
```

### Local File Testing

Run in terminal with standard shell redirection:

```bash
node sol.ts < input.txt
# or with Bun:
bun sol.ts < input.txt
```
