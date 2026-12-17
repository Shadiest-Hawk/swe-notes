# 06. `static`, `const`, `mutable` & Class Members
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/static_and_class_members.cpp](./cpp/static_and_class_members.cpp) | [python/static_and_class_members.py](./python/static_and_class_members.py)
> **Interview TL;DR:** Instance members describe one object's state or behavior; class-level members belong to the type and are shared across its objects. In C++, `static` data has one class-wide storage location, and a `static` member function has no `this` pointer. A `const` member function promises not to modify the object's observable state and is callable through const references. `mutable` permits narrowly scoped implementation state, such as a cache or mutex, to change inside a const operation. Python class attributes are shared until an instance shadows them; `@classmethod` receives the dynamic class and `@staticmethod` receives no implicit argument.

---

## 1. Decide whether state belongs to an object or its class

An instance member answers “what is true about this particular object?” A `User`'s name belongs to that user, and a `Report`'s value belongs to that report. A class-level member answers “what is shared by every object of this type?” A live-object count or a system-wide retry limit should not be copied into each object. It should have one class-owned value, even before any instances exist.

The same distinction applies to behavior. An operation that needs a particular object's fields is an instance method. A factory that creates an object, or a utility that uses only its arguments, can be class-level/static behavior.

## 2. C++ static data members

A static data member is one variable associated with a class, not one copy per object. `Counter::active_count` starts at zero, can be read when there are no `Counter` objects, and every constructor/destructor updates that same value. `Config::max_retries` is class-wide configuration.

Before C++17, a static data member generally needed a separate definition in one source file, in addition to its in-class declaration:

```cpp
class Counter {
public:
    static int count;
};

int Counter::count = 0;
```

That out-of-class definition provides storage and must appear exactly once across the program. C++17 `inline static` lets the declaration and definition live together in the class, including in a header. `static constexpr` is useful for compile-time constants; in modern C++, an in-class `constexpr` static data member is implicitly inline. The full example uses `inline static` for the changing counter and `inline static constexpr` for the retry limit.

> ⚠️ **Trap:** Declaring `static int count;` in a class does not, by itself, define storage in pre-C++17 code. Forgetting `int Counter::count = 0;` commonly produces an undefined-reference linker error. Conversely, define it once, not in every translation unit.

## 3. C++ static member functions

A static member function belongs to the class and is called as `Counter::count()` or `User::create_admin(...)`. It has **no `this` pointer**, because no particular object is being operated on. It can directly access static members and other static functions, but cannot directly access an instance field or call an instance method: there is no object from which to obtain that state. If it needs instance state, take an object/reference as an argument.

Common uses include factories (`User::create_admin`), class-wide counter access, and stateless utilities (`User::valid_name`). Static does not mean “one call at a time” or “immutable”; it describes the member's relationship to the class.

> ⚠️ **Trap:** A static member function cannot refer directly to `name` or `value()` as if an object were implicitly present. Pass an object explicitly, or make the operation an instance method when it fundamentally needs that object's state.

## 4. `const` correctness and `mutable`

A const member function, such as `int value() const`, promises not to change the object's observable state. In such a function, `this` behaves as a pointer to const object (`const Report* const`): the pointer itself cannot be redirected, and the object cannot be changed through it except for `mutable` members. This is why a const object or a `const T&` parameter can call only const-qualified member functions. Mark getters and other non-mutating operations `const` so callers do not lose access just because they hold a const reference.

A **const data member** cannot be assigned after construction, so it must be initialized in the member initializer list. The `User` constructor initializes `name` and `is_admin` there. This also means ordinary assignment of a `User` is restricted; choose const members when immutability is part of the type's design, not just as decoration.

`mutable` supports **logical constness**. The object's externally visible value remains unchanged even as an internal implementation detail changes. `Report::cached_value()` memoizes a derived square while preserving the report's logical value. The cache fields are mutable, and a mutable `std::mutex` allows locking inside a const method. The lock protects shared cache state if multiple threads call the method concurrently. `mutable` should be limited to such internal details; it is not a general escape hatch from const correctness.

> ⚠️ **Trap:** If `value()` is written as `int value()` without the trailing `const`, a caller holding `const Report&` cannot call it. Const qualification is part of the member function's interface and overload signature.

## 5. Python comparison

Python class attributes correspond roughly to class-level state. `Counter.active_count` and `Config.max_retries` are available through the class and, absent shadowing, through instances. Python does not enforce C++-style constness: a `@property` can provide read-only access through its public interface, but callers can still alter ordinary attributes or deliberately access underscored implementation details.

A mutable class attribute is especially easy to misuse: `items = []` creates one list shared by all instances. Mutating it through one instance changes what the others see. Assigning `self.items = []` in `__init__` creates an instance attribute that shadows the class attribute, giving each instance its own list.

`@staticmethod` receives no implicit object or class argument, much like a C++ static function. `@classmethod` receives `cls`, the class used for the call. That makes it useful for alternative constructors: `return cls(...)` creates the right subclass when inherited. In the example, `User.create_admin("Ada")` constructs an admin; `User.valid_name(...)` is a stateless utility. `Report.cached_value` is exposed as a property, and `User.is_admin` demonstrates read-only property access.

## 6. Runnable example and exact output

The complete C++ source is [static_and_class_members.cpp](./cpp/static_and_class_members.cpp). Its code is reproduced below without changes:

```cpp
#include <iostream>
#include <mutex>
#include <string>
#include <utility>

class Counter {
public:
    inline static int active_count = 0;

    Counter() { ++active_count; }
    Counter(const Counter&) { ++active_count; }
    ~Counter() { --active_count; }

    static int count() { return active_count; }
};

class Config {
public:
    inline static constexpr int max_retries = 3;
};

class User {
public:
    const std::string name;
    const bool is_admin;

    User(std::string user_name, bool admin)
        : name(std::move(user_name)), is_admin(admin) {}

    static User create_admin(const std::string& user_name) {
        return User(user_name, true);
    }

    static bool valid_name(const std::string& user_name) {
        return !user_name.empty();
    }
};

class Report {
public:
    explicit Report(int value) : value_(value) {}

    int value() const { return value_; }
    int cached_value() const {
        std::lock_guard<std::mutex> guard(cache_mutex_);
        if (!cache_ready_) {
            cached_value_ = value_ * value_;
            cache_ready_ = true;
        }
        return cached_value_;
    }

private:
    int value_;
    mutable int cached_value_ = 0;
    mutable bool cache_ready_ = false;
    mutable std::mutex cache_mutex_;
};

int main() {
    std::cout << "Counter before objects: " << Counter::count() << '\n';
    {
        Counter first;
        Counter second;
        std::cout << "Counter with two objects: " << Counter::count() << '\n';
    }
    std::cout << "Counter after objects: " << Counter::count() << '\n';
    std::cout << "Maximum retries: " << Config::max_retries << '\n';

    const User admin = User::create_admin("Ada");
    std::cout << "Admin: " << admin.name << ", " << std::boolalpha << admin.is_admin << '\n';
    std::cout << "Valid name: " << User::valid_name(admin.name) << '\n';

    const Report report(7);
    std::cout << "Report value: " << report.value() << '\n';
    std::cout << "Cached square: " << report.cached_value() << '\n';
}
```

Expected output:

```text
Counter before objects: 0
Counter with two objects: 2
Counter after objects: 0
Maximum retries: 3
Admin: Ada, true
Valid name: true
Report value: 7
Cached square: 49
```

The Python companion additionally prints the class-list sharing and instance-shadowing demonstrations. See [static_and_class_members.py](./python/static_and_class_members.py) for the full idiomatic equivalent and its output.

## 7. Interview Q&A

**Q: Does a static data member exist if no objects exist?**  
Yes. Its storage is associated with the class/program, not an instance. A static function can read it without constructing an object.

**Q: Why can a static member function not access a normal field?**  
It has no `this` pointer, so no implicit object identifies which field to read or modify.

**Q: What does the trailing `const` on a member function mean?**  
The function cannot modify the object's non-mutable state through `this`. It also allows the function to be called on const objects and const references.

**Q: Why use `mutable`?**  
For implementation details that may change without changing the object's logical value, such as a cache or a mutex used by a const operation.

**Q: What is the difference between a Python class attribute and an instance attribute?**  
The class attribute is shared unless an instance defines a same-named attribute, which shadows it. A mutable class value such as a list remains shared when mutated.

**Q: When choose `@classmethod` over `@staticmethod`?**  
Use a class method when behavior needs the dynamic class, commonly to construct `cls(...)` in an inheritance-aware factory. Use a static method when no instance or class context is needed.

## 8. Self-check: cover and recall

- [ ] Explain why an active-object counter belongs to the class, not to each object.
- [ ] State what provides storage for a pre-C++17 static data member and what `inline static` changes in C++17.
- [ ] Explain why a static member function has no `this` pointer and what it can access.
- [ ] Explain how `const T&` changes which member functions a caller may invoke.
- [ ] Distinguish bitwise constness from logical constness; name a valid `mutable` use.
- [ ] Explain why const data members use a member initializer list.
- [ ] Predict what happens when two Python instances mutate a list-valued class attribute.
- [ ] Explain how assigning `self.items` shadows `Class.items`, and why `cls` matters for inherited factories.
