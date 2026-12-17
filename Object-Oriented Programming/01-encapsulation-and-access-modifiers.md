# 01. Encapsulation & Access Modifiers
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/encapsulation.cpp](./cpp/encapsulation.cpp) | [python/encapsulation.py](./python/encapsulation.py)
> **Interview TL;DR:** Encapsulation keeps an object's state and the operations that govern it together, then exposes a small interface that preserves its invariants. Access modifiers control which code can use class members; they support this boundary, but privacy alone does not guarantee a sound design.

## Why encapsulation exists

An object often has rules that must remain true throughout its lifetime. These rules are **invariants**. A bank balance should not become negative through an ordinary withdrawal; a deposit should be positive. If any caller can directly modify the balance, every caller must remember every rule. One forgotten check can corrupt the object's state.

Encapsulation puts the state and the operations that change it behind a controlled interface. It has three practical benefits:

1. **Preserve valid states:** validate requests at the point where state changes.
2. **Decouple representation from contract:** callers depend on operations such as `deposit`, not whether the balance is stored as dollars, cents, or a ledger.
3. **Control access:** sensitive operations and state are reachable only through intended paths. This is useful for safety and security, but language-level privacy is not a substitute for authentication or authorization.

## What encapsulation means

Encapsulation is more than placing fields and methods in one class. A class that makes every field public, or offers a trivial public getter and setter for every private field, has little meaningful boundary. A setter that accepts any value merely relocates an unsafe write.

Expose operations that express valid actions. A read-only balance query can be useful; an unrestricted `set_balance` usually undermines the account's rules. If a caller needs a new capability, add a deliberate operation with clear validation.

### BankAccount walkthrough

The runnable example stores a balance in cents, exposes read-only balance and audit-count queries, and accepts changes only through `deposit` and `withdraw`. Both operations reject non-positive amounts; withdrawal also rejects an amount larger than the balance. Rejected requests leave the balance and audit log unchanged.

The audit log is private representation. The public contract does not expose its container or allow callers to edit it. The implementation could later replace the vector of messages with structured records or persistent storage while keeping the same account operations and balance query. Existing callers need not know how the history is represented.

```cpp
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

class BankAccount {
private:
    std::string owner_;
    int balance_cents_{};
    std::vector<std::string> audit_log_;

public:
    explicit BankAccount(std::string owner, int opening_balance_cents = 0)
        : owner_(std::move(owner)) {
        if (opening_balance_cents < 0) {
            throw std::invalid_argument("opening balance cannot be negative");
        }
        balance_cents_ = opening_balance_cents;
        audit_log_.push_back("account opened");
    }

    int balance_cents() const { return balance_cents_; }
    std::size_t audit_entries() const { return audit_log_.size(); }

    void deposit(int cents) {
        if (cents <= 0) throw std::invalid_argument("deposit must be positive");
        balance_cents_ += cents;
        audit_log_.push_back("deposit");
    }

    void withdraw(int cents) {
        if (cents <= 0) throw std::invalid_argument("withdrawal must be positive");
        if (cents > balance_cents_) throw std::invalid_argument("insufficient funds");
        balance_cents_ -= cents;
        audit_log_.push_back("withdrawal");
    }
};

class ProtectedExample {
protected:
    int value{7};
};
class DerivedExample : public ProtectedExample {
public:
    int read() const { return value; }
};

struct PublicByDefault { int value{1}; };
class PrivateByDefault { int value{2}; };

int main() {
    BankAccount account("Ari", 10000);
    account.deposit(2500);
    account.withdraw(3000);
    std::cout << "Balance (cents): " << account.balance_cents() << '\n';
    std::cout << "Audit entries: " << account.audit_entries() << '\n';
    try { account.withdraw(20000); }
    catch (const std::invalid_argument& error) { std::cout << "Rejected: " << error.what() << '\n'; }
    std::cout << "Derived protected value: " << DerivedExample{}.read() << '\n';
    std::cout << "struct public default: " << PublicByDefault{}.value << '\n';
    // PrivateByDefault{}.value is intentionally inaccessible outside its class.
}
```

Expected output:

```text
Balance (cents): 9500
Audit entries: 3
Rejected: insufficient funds
Derived protected value: 7
struct public default: 1
```

> ⚠️ **Trap:** Public getters and setters for every field are not automatically encapsulation. A public setter that lets callers bypass an invariant is still an uncontrolled interface.

> ⚠️ **Trap:** Returning a non-const reference or pointer to a private member leaks a way to mutate internal state. Prefer values, const views with safe lifetimes, or domain operations.

## C++ access modifiers

Access is checked at compile time. It controls whether a name can be used from a context; it does not change the object's runtime storage layout.

| Member access | Inside declaring class | In derived class | Unrelated outside code |
|---|---:|---:|---:|
| `public` | Yes | Yes | Yes |
| `protected` | Yes | Yes, subject to inheritance access rules | No |
| `private` | Yes | No | No |

`private` members are accessible to the class's own member functions and friends. A derived class does not gain access to a base class's private members; the base can provide protected/public operations when derived behavior needs them. With `protected` inheritance, the effective accessibility of inherited public/protected members is reduced for further derived classes and outside callers; with private inheritance, those inherited members become private in the derived class.

`class` and `struct` have the same capabilities in C++. Their defaults differ: a `class` starts with private member access and private inheritance; a `struct` starts with public member access and public inheritance. Explicit labels can change either default.

> ⚠️ **Trap:** In C++, `struct` versus `class` differs only in default member and inheritance visibility. It is not a separate feature set or a “data-only” restriction.

### Java comparison and `friend`

| Language/access form | Meaning |
|---|---|
| C++ `public` | Accessible wherever the object/member is visible |
| C++ `protected` | Class, derived classes under C++ access rules, and friends |
| C++ `private` | Declaring class and friends |
| Java `public` / `protected` / `private` | Similar broad intent, with Java-specific package and inheritance rules |
| Java default (no modifier) | Package-private: accessible within the same package; not a C++ access label |

C++ `friend` lets a specifically named function or class access private and protected members. It is appropriate for narrowly coupled operations, such as a stream insertion operator that needs to inspect an object's representation. Prefer public operations where practical. Too many friends create many paths into the representation and make future changes harder, weakening the boundary encapsulation was meant to provide.

## Python's convention-based boundary

Python does not enforce C++-style access modifiers. A single leading underscore, such as `_balance`, signals “internal; callers should treat this as non-public.” A double leading underscore, such as `__balance`, triggers name mangling: Python rewrites the attribute name using the class name to reduce accidental clashes in subclasses. It is not a security barrier, and determined code can still access it.

Use `@property` to expose a computed or read-only view while preserving a stable attribute-like interface. A property setter can validate writes when writable state is genuinely part of the public contract. The companion Python file uses `_owner`, `__balance_cents`, properties for read-only queries, and `ValueError` for rejected operations.

## Interview Q&A

**Q: Is data hiding the same as encapsulation?**  
A: Data hiding is one technique. Encapsulation also groups behavior with state and defines controlled operations that preserve invariants.

**Q: Why not make fields public and trust callers?**  
A: Every caller then needs to know and correctly enforce the object's rules. Central validation reduces duplicated assumptions and invalid states.

**Q: Can a derived C++ class access a base class's private member?**  
A: No. It can access protected base members, subject to the inheritance access rules, or use an operation the base exposes.

**Q: Does `private` make data secure?**  
A: It restricts source-level access through the language. It does not encrypt memory, authenticate users, or protect against arbitrary memory corruption.

**Q: What is the difference between a C++ `struct` and `class`?**  
A: Their default member and inheritance access: public for `struct`, private for `class`.

## Self-check

- [ ] Define encapsulation and distinguish it from merely hiding fields.
- [ ] Explain what an invariant is and identify the account's balance rules.
- [ ] Describe why deposit and withdrawal validate inputs before changing state.
- [ ] Explain how a private audit representation can change without changing callers.
- [ ] State who can access C++ public, protected, and private members.
- [ ] Recall the default member and inheritance access of `struct` and `class`.
- [ ] Explain Java package-private access and how it differs from C++.
- [ ] Describe Python underscore convention, name mangling, and properties.
- [ ] Explain why unrestricted setters, mutable references, and excessive `friend` use weaken encapsulation.
