# 05. Constructors, Destructors, `this` & Object Lifecycle
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/constructors_and_lifecycle.cpp](./cpp/constructors_and_lifecycle.cpp) | [python/constructors_and_lifecycle.py](./python/constructors_and_lifecycle.py)
> **Interview TL;DR:** An object's lifetime begins when its storage exists and initialization succeeds; constructors establish its valid state, methods use it, and cleanup happens when its lifetime ends. C++ uses deterministic scope-based destruction and RAII. Prefer standard resource-owning types so the compiler-generated copy/move/destruction behavior is correct (Rule of Zero). If a class directly owns a raw resource, copying must duplicate ownership safely, moving must transfer it, and destruction must release it exactly once.

---

## 1. Object lifecycle: from storage to cleanup

An object is more than a block of bytes. Its **lifetime** is the interval during which it has been initialized as an object of its type and can be used according to that type's rules.

```text
storage is obtained → initialization / constructor → use → destructor / cleanup
```

The details vary by language and object type:

- **Creation:** storage is allocated (on a stack, heap, or as part of another object), then initialization runs. A C++ constructor runs as part of initialization; in Python, calling a class constructs an instance, normally invoking `__new__` and then `__init__`.
- **Usage:** methods operate on the initialized object. Its invariants—conditions that must stay true, such as “marks is nonnegative”—should hold whenever it is exposed for use.
- **End of lifetime:** C++ calls a destructor deterministically when an automatic object leaves scope or an owning object is destroyed. Python reclaims unreachable objects through its memory-management implementation; exact reclamation timing is not generally a language-level promise. Resource cleanup should be explicit, commonly through a context manager.

Allocation and construction are related but distinct. A C++ `new T(...)` expression both obtains dynamic storage and constructs a `T`; `delete` destroys the object and releases that storage. A local `T value(...)` has storage provided by its scope and is destroyed automatically at scope exit. Constructor failure means the object was not fully constructed: already-constructed base classes and members are cleaned up, but the object's own destructor is not called.

> ⚠️ **Trap:** “The object was allocated” does not always mean “the object is ready to use.” Storage can exist before construction completes. Use an object only after successful initialization.

---

## 2. C++ constructors: establish a valid initial state

A constructor has the class name, no return type, and runs when an instance is initialized. It should leave the object ready for use. Constructors can be overloaded, so the arguments select how an object is initialized.

### 2.1 Default and parameterized constructors

A **default constructor** can be called with no arguments. If a class declares no constructors, the compiler may implicitly declare a default constructor. Once you declare a constructor that takes parameters, the compiler does **not** automatically add a no-argument constructor. You can request the usual compiler-generated behavior with `= default`, or forbid a function such as copying with `= delete`.

A **parameterized constructor** takes values needed to initialize the object. Multiple constructors with distinct parameter lists are constructor **overloading**. Default member initializers such as `int marks{0};` also provide defaults when a constructor does not explicitly initialize that member.

The complete runnable C++ demonstration is [constructors_and_lifecycle.cpp](./cpp/constructors_and_lifecycle.cpp). Its output for default and parameterized construction, chaining, mandatory initialization, and an explicit constructor is:

```text
-- constructors and this --
Unnamed scored 0
Mira scored 95
const/reference initialized: 7/7
explicit value: 3
```

`NonCopyable` in the example shows `= delete`: attempts to copy that type are rejected at compile time. `Student()` shows a defaulted constructor; because the class has default member initializers, a default-constructed instance begins as `Unnamed` with zero marks.

### 2.2 Member initializer lists

A **member initializer list** appears after the constructor's colon and before its body:

```cpp
Student(std::string n, int m) : name(std::move(n)), marks(m) {}
```

This constructs each member directly from its initial value. If instead the body assigned to `name` and `marks`, each member would first be default-constructed and then assigned. Direct initialization avoids that extra step, and can avoid extra work for expensive members. It is required for `const` members, reference members, and base/member objects that have no default constructor: those must already be initialized before the constructor body begins.

The actual declaration order controls construction order: base classes first, then members in the order they are declared in the class, regardless of the order written in the initializer list. Write the list in declaration order to make dependencies clear and avoid warnings.

> ⚠️ **Trap:** Putting `const int value;` or `int& reference;` in a class and trying to assign it in the constructor body cannot work. Such members need initializer-list initialization. Also, initializer-list order does not override member declaration order.

### 2.3 `explicit`: block accidental conversions

A one-argument constructor can implicitly convert its argument to the class type unless declared `explicit`. That can make an unrelated-looking function call compile by silently constructing a temporary. Use `explicit` when that conversion should only happen when the caller spells it out.

In the demonstration, `ExplicitCount{3}` is accepted by `print_count`, while `print_count(3)` is rejected because the constructor is explicit. This is a useful default for single-argument constructors unless implicit conversion is an intentional part of the type's interface.

> ⚠️ **Trap:** Forgetting `explicit` can allow surprising conversions and overload selection. It is easy to introduce accidentally when adding a one-argument constructor to an existing type.

---

## 3. `this` in C++ and `self` in Python

Every non-static C++ member function operates on a particular object. Conceptually, the compiler passes that object's address as a hidden first argument, often described as `ClassName* const this` for a non-const member function. The pointer itself cannot be reseated, but the object it points to may be modified. In a `const` member function, the effective object pointer is to `const ClassName`.

This hidden pointer explains two common uses:

- **Disambiguation:** `this->marks = marks;` makes clear the left `marks` is the member and the right `marks` is the parameter.
- **Chaining:** returning `*this` returns the current object by reference, allowing calls such as `student.set_marks(95).print()` without making a copy.

Static member functions have no current instance, so they have no `this` pointer. Python makes the instance parameter visible: `self` is an ordinary first parameter supplied when an instance method is called. The name `self` is a strong convention, not a reserved keyword. `self.name = name` updates that particular instance.

---

## 4. Copying: value equality versus shared ownership

A **copy constructor** creates a new object from an existing object. A **copy assignment operator** replaces the state of an already-existing object with another object's state. In C++, their familiar signatures are `T(const T&)` and `T& operator=(const T&)`.

For members such as `int` and `std::string`, ordinary memberwise copying usually has the expected value semantics. A pointer member is different: memberwise copy copies the address, not the resource it points to. Two objects then believe they own the same allocation. When both destructors free it, the program can double-free; if one frees it first, the other's pointer dangles.

**Shallow copy** duplicates the pointer value. **Deep copy** allocates a separate resource and copies the resource's contents. The C++ `RawBuffer` example implements a deep-copy constructor and copy assignment; modifying the copy leaves the original unchanged. The example's copy assignment first builds a replacement buffer, then swaps ownership by deleting the old buffer and storing the replacement, so self-assignment does not lose data.

In Python, `copy.copy` creates a shallow copy: the outer object is new, while nested mutable objects are shared. `copy.deepcopy` recursively copies nested contents (subject to custom behavior and types that cannot meaningfully be copied). In the Python example, appending through the shallow copy changes the original's list, but the deep copy's list stays independent:

```text
-- shallow and deep copy --
copy values: [1, 2, 3]/[1, 2]
```

> ⚠️ **Trap:** A default copy of an owning raw pointer is not a deep copy. Do not define a destructor for a raw owning pointer and leave copying as the compiler's memberwise copy; that is the classic double-free bug.

---

## 5. Move semantics and the Rule of 0 / 3 / 5

A **move constructor** and **move assignment operator** let a type take over a resource from an object that is about to be discarded. Their usual signatures accept `T&&`, an rvalue reference. A move should leave the source valid and safely destructible, often empty. For a heap buffer, transferring a pointer and size is O(1); copying all its elements is O(n). `std::move` itself does not move anything: it casts an expression to an rvalue category so a matching move operation can be selected.

The example's `RawBuffer` move constructor and assignment transfer the allocation using `std::exchange`, nulling the source pointer and zeroing its size. Both are marked `noexcept`. This matters because standard containers can prefer copying over moving during some operations when a move might throw, to preserve strong exception guarantees. Mark a move `noexcept` only when it truly cannot throw.

The program prints:

```text
-- copy and move --
deep copy values: 42/9
move sizes: 0/2
```

The moved-from object's exact contents are generally not specified for standard types, but it must remain valid for destruction and assignment. For this custom type we deliberately define its post-move state as empty.

| Rule | Practical guidance |
|---|---|
| **Rule of Zero** | Prefer member types that already manage resources correctly: `std::string`, `std::vector`, smart pointers such as `std::unique_ptr`. Then let the compiler generate copy/move/destruction as appropriate; write no special member functions for resource management. |
| **Rule of Three** | If a class must directly manage a resource and defines any of destructor, copy constructor, or copy assignment, it usually needs all three so ownership and copying are consistent. |
| **Rule of Five** | In modern C++, include move constructor and move assignment with those three when directly managing a resource and when moving is meaningful. |

`RawBuffer` demonstrates the Rule of Five. The `vector<string>` example demonstrates the Rule of Zero: copying the vector safely copies its values, and its size grows independently. The printed sizes are `2/3`.

> ⚠️ **Trap:** Reaching for manual `new`/`delete` creates ownership, exception-safety, copy, move, and cleanup obligations. Prefer Rule of Zero: standard containers and RAII wrappers already solve these problems.

---

## 6. Destructors, RAII, and garbage collection

A C++ **destructor** is named `~ClassName()` and runs when an object's lifetime ends. It releases resources owned by that object: memory, file handles, locks, sockets, or other scarce system resources. A destructor should not throw exceptions. Destruction happens in reverse construction order: local objects in reverse declaration order, and class members in reverse member declaration order.

**RAII** means Resource Acquisition Is Initialization. Put a resource under the ownership of an object so acquiring it creates the owner and the owner's destructor releases it. When a scope exits—normally, via `return`, or while unwinding an exception—local RAII objects are destroyed. This makes cleanup predictable and prevents forgotten release paths. `std::lock_guard`, `std::vector`, `std::unique_ptr`, and file-stream types are common examples.

The `ScopedResource` example prints acquisition and release around a lexical block:

```text
-- deterministic cleanup --
acquire report.txt
use report.txt
release report.txt
scope ended
```

Garbage-collected languages separate object reachability from deterministic resource release. Java and Python runtimes automatically reclaim memory when objects are no longer reachable, but the exact time may not be predictable. CPython commonly combines reference counting with a cyclic garbage collector for unreachable reference cycles; tracing collectors such as mark-and-sweep identify reachable objects from roots and reclaim unreachable ones. A finalizer such as Python `__del__` is not a reliable substitute for closing a file or releasing a lock: timing and behavior can vary, especially around cycles and interpreter shutdown.

For deterministic cleanup in Python, use a **context manager** with `with`; `__enter__` acquires or prepares the resource and `__exit__` releases it, including when the block exits by exception. Python's context manager is the closest everyday counterpart to C++ RAII. The Python example intentionally shows both `with` cleanup and a `__del__` note; its finalizer message says its timing is implementation-dependent.

> ⚠️ **Trap:** A destructor is a deterministic C++ lifetime hook. A garbage-collected finalizer is not the same guarantee. Do not rely on `__del__` timing for critical cleanup; use `with` or an explicit `close()` protocol.

---

## 7. Complete runnable C++ listing

The following program is [cpp/constructors_and_lifecycle.cpp](./cpp/constructors_and_lifecycle.cpp) verbatim (Python equivalent: [python/constructors_and_lifecycle.py](./python/constructors_and_lifecycle.py)):

```cpp
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Student {
public:
    Student() = default;
    Student(std::string n, int m) : name(std::move(n)), marks(m) {}

    Student(const Student&) = default;
    Student& operator=(const Student&) = default;
    Student(Student&&) noexcept = default;
    Student& operator=(Student&&) noexcept = default;

    Student& set_marks(int m) {
        this->marks = m;
        return *this;
    }

    void print() const {
        std::cout << name << " scored " << marks << '\n';
    }

private:
    std::string name{"Unnamed"};
    int marks{0};
};

class NonCopyable {
public:
    NonCopyable() = default;
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
};

class MustInitialize {
public:
    explicit MustInitialize(const int& value) : constant(value), reference(value) {}

    void print() const {
        std::cout << "const/reference initialized: " << constant << '/' << reference << '\n';
    }

private:
    const int constant;
    const int& reference;
};

class ExplicitCount {
public:
    explicit ExplicitCount(int value) : value(value) {}
    int get() const { return value; }

private:
    int value;
};

class RawBuffer {
public:
    explicit RawBuffer(std::size_t size) : size(size), data(new int[size]{}) {}

    RawBuffer(const RawBuffer& other) : size(other.size), data(new int[other.size]) {
        for (std::size_t i = 0; i < size; ++i) {
            data[i] = other.data[i];
        }
    }

    RawBuffer& operator=(const RawBuffer& other) {
        if (this != &other) {
            int* replacement = new int[other.size];
            for (std::size_t i = 0; i < other.size; ++i) {
                replacement[i] = other.data[i];
            }
            delete[] data;
            data = replacement;
            size = other.size;
        }
        return *this;
    }

    RawBuffer(RawBuffer&& other) noexcept : size(other.size), data(std::exchange(other.data, nullptr)) {
        other.size = 0;
    }

    RawBuffer& operator=(RawBuffer&& other) noexcept {
        if (this != &other) {
            delete[] data;
            size = other.size;
            data = std::exchange(other.data, nullptr);
            other.size = 0;
        }
        return *this;
    }

    ~RawBuffer() {
        delete[] data;
    }

    int& at(std::size_t index) { return data[index]; }
    int at(std::size_t index) const { return data[index]; }
    std::size_t length() const { return size; }

private:
    std::size_t size;
    int* data;
};

class ScopedResource {
public:
    explicit ScopedResource(std::string label) : label(std::move(label)) {
        std::cout << "acquire " << this->label << '\n';
    }
    ~ScopedResource() { std::cout << "release " << label << '\n'; }
    ScopedResource(const ScopedResource&) = delete;
    ScopedResource& operator=(const ScopedResource&) = delete;

private:
    std::string label;
};

void print_count(ExplicitCount count) {
    std::cout << "explicit value: " << count.get() << '\n';
}

int main() {
    std::cout << "-- constructors and this --\n";
    Student default_student;
    default_student.print();
    Student student("Mira", 90);
    student.set_marks(95).print();
    const int source = 7;
    MustInitialize initialized(source);
    initialized.print();
    print_count(ExplicitCount{3});

    std::cout << "-- copy and move --\n";
    RawBuffer original(2);
    original.at(0) = 42;
    RawBuffer copied = original;
    copied.at(0) = 9;
    std::cout << "deep copy values: " << original.at(0) << '/' << copied.at(0) << '\n';
    RawBuffer moved = std::move(original);
    std::cout << "move sizes: " << original.length() << '/' << moved.length() << '\n';

    std::cout << "-- rule of zero --\n";
    std::vector<std::string> names{"Ada", "Lin"};
    auto names_copy = names;
    names_copy.push_back("Grace");
    std::cout << "vector sizes: " << names.size() << '/' << names_copy.size() << '\n';

    std::cout << "-- deterministic cleanup --\n";
    {
        ScopedResource file("report.txt");
        std::cout << "use report.txt\n";
    }
    std::cout << "scope ended\n";
}
```

---

## 8. Interview Q&A

**Q1. What is an object lifecycle?**
It is the period from successful initialization through use to end-of-lifetime cleanup. Storage allocation and object initialization are related but distinct steps.

**Q2. What happens if a class declares a parameterized constructor but no default constructor?**
The compiler does not implicitly add a no-argument constructor. Add one explicitly (possibly `= default`) if default construction should be supported.

**Q3. Why use a member initializer list?**
It directly constructs members, avoiding default construction followed by assignment. It is required for `const` and reference members and for members or bases without default constructors.

**Q4. What does `explicit` do?**
It prevents a constructor from being used for unintended implicit conversions. The caller must construct the type explicitly, for example `ExplicitCount{3}`.

**Q5. What does `this` mean?**
It is the implicit pointer to the current C++ object in a non-static member function. It can disambiguate a member from a parameter or return `*this` by reference for chaining.

**Q6. Why can default copying be dangerous for raw pointers?**
It copies the pointer address, not the pointed-to resource. Two owners may free the same resource or one may leave the other with a dangling pointer.

**Q7. Copy versus move?**
Copy creates independent value/resource state according to the type's copy contract. Move transfers resources from an expiring source, often in constant time; the source remains valid but may be empty.

**Q8. What are the Rule of Three and Rule of Five?**
If directly managing a resource and defining one of destructor, copy constructor, or copy assignment, define the other two consistently. In modern C++, consider move constructor and move assignment too, giving the Rule of Five.

**Q9. What is the Rule of Zero?**
Compose a class from types that already manage their own resources and avoid hand-written special member functions. It is the preferred approach for most application classes.

**Q10. What does RAII guarantee that garbage collection does not?**
RAII ties cleanup to a deterministic C++ object's lifetime, including scope exit during exception unwinding. Garbage collection reclaims unreachable memory eventually according to runtime behavior; it does not promise prompt resource release.

**Q11. Is Python `__del__` the same as a C++ destructor?**
No. Python finalizer timing is not generally deterministic and it is unreliable for critical resource cleanup. Use a context manager (`with`) for deterministic release.

**Q12. Why mark move operations `noexcept`?**
It tells callers and standard containers that the move cannot throw, allowing efficient moves where exception guarantees matter. The promise must be true.

---

## Self-check (cover and recall)

- [ ] I can trace storage acquisition, initialization, use, and destruction for a C++ object.
- [ ] I can distinguish a compiler-generated default constructor from `= default` and `= delete`.
- [ ] I can explain constructor overloading and why a parameterized constructor suppresses the implicit default constructor.
- [ ] I can explain direct member initialization, declaration order, and why `const` and reference members need initializer lists.
- [ ] I can describe an accidental implicit conversion and prevent it with `explicit`.
- [ ] I can explain C++ `this`, Python `self`, member disambiguation, and fluent method chaining.
- [ ] I can distinguish copy construction from copy assignment and show why shallow copying an owned raw pointer is unsafe.
- [ ] I can explain move construction/assignment, `std::move`, the valid moved-from state, and `noexcept`.
- [ ] I can choose between the Rule of Zero, Three, and Five and justify preferring standard resource-owning types.
- [ ] I can explain RAII cleanup on normal scope exit and exceptions, and compare it with garbage collection.
- [ ] I can describe shallow versus deep copying in Python and use context managers instead of relying on `__del__`.
