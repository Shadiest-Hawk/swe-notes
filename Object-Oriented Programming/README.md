# Object-Oriented Programming (OOP) — Complete Study & Interview Notes

General Object-Oriented Programming study notes built from first principles for deep conceptual understanding and rapid pre-interview revision. Grounded in [`Resources/OOPS COMPLETE NOTES - Shivansh Vasu.pdf`](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) and expanded with memory models, design trade-offs, common traps, and runnable examples.

> **How to read a file:** Start with the **Interview TL;DR**, read the first-principles explanations and walkthroughs, watch the `> ⚠️ **Trap:**` callouts, run or trace the C++ listing (with Python equivalents in [`./python/`](./python/)), and finish with **Interview Q&A** + **Self-check (cover & recall)**.
>
> **Code layout:** All Markdown notes embed **C++** examples matching [`./cpp/`](./cpp/) verbatim, while [`./python/`](./python/) holds the idiomatic Python equivalents with matching behavior.

---

## Study Roadmap

| # | Module | Topics Covered | C++ | Python |
|---|---|---|---|---|
| 00 | [Introduction, Procedural vs OOP & Classes and Objects](./00-introduction-classes-and-objects.md) | Why OOP, state/behavior/identity, procedural vs OOP trade-offs, class vs object, C++ storage & `this` model, four pillars preview | [classes_and_objects.cpp](./cpp/classes_and_objects.cpp) | [classes_and_objects.py](./python/classes_and_objects.py) |
| 01 | [Encapsulation & Access Modifiers](./01-encapsulation-and-access-modifiers.md) | Invariants vs blind getters/setters, `BankAccount` walkthrough, `public`/`protected`/`private`, `struct` vs `class`, `friend`, Java package-private comparison, Python `_`/`__`/`@property` | [encapsulation.cpp](./cpp/encapsulation.cpp) | [encapsulation.py](./python/encapsulation.py) |
| 02 | [Abstraction, Abstract Classes & Interfaces](./02-abstraction-abstract-classes-and-interfaces.md) | Abstraction vs encapsulation, pure virtual functions (`= 0`), abstract bases with state/constructors, C++ interface convention, virtual destructors, abstract class vs interface | [abstraction_and_interfaces.cpp](./cpp/abstraction_and_interfaces.cpp) | [abstraction_and_interfaces.py](./python/abstraction_and_interfaces.py) |
| 03 | [Inheritance](./03-inheritance.md) | "Is-a" & Liskov intuition, single/multilevel/hierarchical/multiple/hybrid shapes, diamond problem & `virtual` inheritance (vs Python C3 MRO), access modes, ctor/dtor order, slicing & name hiding | [inheritance.cpp](./cpp/inheritance.cpp) | [inheritance.py](./python/inheritance.py) |
| 04 | [Polymorphism](./04-polymorphism.md) | Compile-time (function/operator overloading, templates) vs runtime (`virtual`, `override`, `final`), static binding trap, `vptr`/`vtable` model, virtual destructors, Python duck typing & `@singledispatch` | [polymorphism.cpp](./cpp/polymorphism.cpp) | [polymorphism.py](./python/polymorphism.py) |
| 05 | [Constructors, Destructors, `this` & Object Lifecycle](./05-constructors-destructors-this-and-lifecycle.md) | Lifecycle, default/parameterized/`explicit` ctors, member initializer lists, `this`/`self` & chaining, shallow vs deep copy, move semantics (`noexcept`), Rule of 0/3/5, RAII vs GC (`with` vs `__del__`) | [constructors_and_lifecycle.cpp](./cpp/constructors_and_lifecycle.cpp) | [constructors_and_lifecycle.py](./python/constructors_and_lifecycle.py) |
| 06 | [`static`, `const`, `mutable` & Class Members](./06-static-const-and-class-members.md) | Class-wide vs instance state, `inline static` & `static constexpr`, static functions (no `this`), `const` methods & `mutable` logical constness, Python class-attribute traps & `@classmethod`/`@staticmethod` | [static_and_class_members.cpp](./cpp/static_and_class_members.cpp) | [static_and_class_members.py](./python/static_and_class_members.py) |
| 07 | [Object Relationships: Association, Aggregation & Composition](./07-relationships-association-aggregation-composition.md) | "Is-a" vs "Has-a" vs "Uses-a", Association (1:1/1:N/M:N), Aggregation (hollow diamond, independent lifetime), Composition (filled diamond, exclusive lifetime), composition over inheritance | [relationships.cpp](./cpp/relationships.cpp) | [relationships.py](./python/relationships.py) |
| 08 | [OOP Mini Project, SOLID Principles & Master Interview Q&A](./08-oop-mini-project-solid-and-interview-qa.md) | Role-based access mini-system combining all OOP pillars, SOLID principles with failure/fix intuition, 30 master interview Q&As, 60-second pre-interview cheat sheet | [oop_mini_project.cpp](./cpp/oop_mini_project.cpp) | [oop_mini_project.py](./python/oop_mini_project.py) |

---

## Suggested Study Order

For a complete first pass, read in order (**00 -> 08**):

1. **Foundations & the Four Pillars:** `00` -> `01` -> `02` -> `03` -> `04`
2. **Object Mechanics & Class Design:** `05` -> `06` -> `07`
3. **Synthesis, SOLID & Rapid Revision:** `08`

### Targeted Interview Revision Map

- **"Class vs object, procedural vs OOP"** -> `00`
- **"Encapsulation vs abstraction, abstract class vs interface"** -> `01`, `02`
- **"Inheritance types, diamond problem, slicing, `public`/`protected`/`private`"** -> `03`
- **"Overloading vs overriding, `vtable`/`vptr`, virtual destructor"** -> `04`
- **"Constructors, `this`, shallow vs deep copy, Rule of 0/3/5, RAII vs GC"** -> `05`
- **"`static`, `const` correctness, `mutable`, `@classmethod` vs `@staticmethod`"** -> `06`
- **"Association vs aggregation vs composition, composition over inheritance"** -> `07`
- **"SOLID principles & top 30 rapid-fire OOP questions"** -> `08`

---

## Running the Code Examples

Compile and run any C++ example with C++20 and strict warnings:

```bash
g++ -std=c++20 -Wall -Wextra -Wpedantic cpp/inheritance.cpp -o /tmp/inheritance && /tmp/inheritance
```

Run the matching Python equivalent:

```bash
python3 python/inheritance.py
```

---

## Resources

- **Primary Concise Notes:** [`Resources/OOPS COMPLETE NOTES - Shivansh Vasu.pdf`](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf)
