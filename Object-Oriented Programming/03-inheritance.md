# 03. Inheritance
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/inheritance.cpp](./cpp/inheritance.cpp) | [python/inheritance.py](./python/inheritance.py)
> **Interview TL;DR:** Inheritance lets a specialized type reuse and extend a general type. Use public inheritance when every derived object can safely stand in for its base (an “is-a” promise); prefer composition for “has-a.” C++ supports five common shapes, with virtual inheritance solving repeated base subobjects in diamonds. Constructors run base-to-derived; destruction runs in reverse. Polymorphic base APIs generally need virtual functions and reference/pointer parameters to avoid slicing.

## 1. Meaning and purpose

Inheritance defines a new class (the **derived class**) using an existing class (the **base class**) as a foundation. It expresses generalization and specialization: `Person` is general, while `Student` is a more specific kind of `Person`; `Vehicle` can be specialized as `Car`, `Bike`, or `Truck`; `Animal` can be specialized as `Dog`.

```text
Person
  ▲
Student

Vehicle
  ▲
  ├── Car
  ├── Bike
  └── Truck

Animal
  ▲
 Dog
```

It can share implementation and enable **polymorphic substitution**: code using a base interface can operate on different derived forms. The design promise is stronger than “these classes share code.” A `Student` should be usable wherever a `Person` is expected without breaking what that code reasonably expects. This is the intuition behind the **Liskov Substitution Principle**. If the derived type weakens expected behavior or imposes surprising restrictions, the inheritance relationship is likely wrong.

## 2. Five inheritance shapes

In the diagrams, arrows point from the more specific derived class to its base. In C++, `struct B : public A` and `class B : public A` mean public inheritance; a `class` defaults to private inheritance if the access mode is omitted. Each diagram is a shape, not a separate language feature.

### 2.1 Single

One derived type has one direct base.

```text
A
▲
B
```

`B : public A` lets a `B` be used as an `A`, subject to accessible conversions and members.

### 2.2 Multilevel

A derived type becomes the base of another derived type.

```text
A
▲
B
▲
C
```

For `A <- B <- C`, a `C` inherits accessible behavior along the chain. Keep the chain meaningful: deep chains can make behavior and change impact hard to follow.

### 2.3 Hierarchical

Several derived types share one base.

```text
    A
  ▲ │ ▲
  B C D
```

For example, `Car`, `Bike`, and `Truck` can each specialize `Vehicle`; client code can work with their shared `Vehicle` interface.

### 2.4 Multiple

One derived type has more than one direct base.

```text
A   B
 ▲ ▲
  C
```

C++ and Python support multiple class inheritance. Java classes have one direct superclass; Java interfaces can still be implemented in multiples. A C++ declaration might be `struct C : public A, public B {};`. It inherits from both, so name collisions and duplicated common ancestors must be considered.

### 2.5 Hybrid

Hybrid inheritance combines shapes, such as hierarchical branches that join through multiple inheritance.

```text
    A
   / \
  B   C
   \ /
    D
```

This familiar diamond is also a multiple-inheritance case and raises the diamond problem when both paths contain their own `A` subobject.

## 3. Diamond problem and virtual inheritance

Without virtual inheritance, `B` and `C` each contain an `A` subobject. Consequently `D` contains two `A::x` members, and `d.x` is ambiguous: the compiler cannot infer whether the path is `D -> B -> A` or `D -> C -> A`.

```text
       A
      / \
     B   C
      \ /
       D
```

C++ lets each intermediate class declare the common base as virtual: `struct B : virtual public A {};`. Then the most-derived object (`D`) contains one shared `A` subobject, so `d.x` identifies that one member. The most-derived class is responsible for initializing a virtual base. Virtual inheritance addresses duplicate base state; it does not resolve every possible name conflict between `B` and `C`.

Python handles method lookup through its **method resolution order (MRO)**, computed with C3 linearization. Cooperative `super()` follows that MRO, typically visiting a common diamond ancestor once when each class delegates correctly. It is method-resolution behavior rather than C++-style virtual base subobject layout.

## 4. C++ inheritance access modes

The inheritance access mode controls how inherited `public` and `protected` members are exposed through the derived class. A base class's `private` members remain inaccessible directly in the derived class in all modes (although they still exist as base state and can be managed through base methods).

| Base member access | `public` inheritance | `protected` inheritance | `private` inheritance |
|---|---|---|---|
| `public` | `public` | `protected` | `private` |
| `protected` | `protected` | `protected` | `private` |
| `private` | inaccessible directly | inaccessible directly | inaccessible directly |

Public inheritance preserves the public interface and the implicit derived-to-base relationship. It most directly models “is-a.” Protected/private inheritance instead restricts that interface and often indicates implementation reuse; consider composition if the relationship is “has-a.”

## 5. Construction and destruction order

Constructing a derived object first constructs its base subobject, then its members in declaration order, and finally runs the derived constructor body. For a hierarchy, base constructors run from the oldest ancestor down to the most-derived class. Destruction reverses the sequence exactly: derived destructor body, members in reverse declaration order, then base destructor(s) from derived toward the oldest ancestor.

```text
Construction: base -> members -> derived body
Destruction:  derived body -> members (reverse) -> base
```

When deleting a derived object through a base pointer, the base destructor must be `virtual`; otherwise behavior is undefined. The C++ example prints the `Entity -> Person -> Student` constructor order and reverse destructor order. Its by-value call also shows slicing, described below.

## 6. Common traps

### Object slicing

Passing a derived object by value to a base parameter copies only the base subobject. Derived-only state is sliced away, and virtual dispatch then sees a base object. In the runnable example, `describe(const Entity&)` preserves the dynamic `Student` behavior and reports `student`; `by_value(Entity)` receives a sliced `Entity` copy and reports `entity`. Use a reference or pointer for polymorphic APIs; use value semantics when copying only the base value is intended.

### Name and method hiding in C++

Declaring a function with the same name in a derived class hides all base overloads of that name during lookup, even when the signatures differ. `using Base::fn;` brings the base overload set into the derived scope. An `override` function replaces a matching virtual function; it does not by itself unhide unrelated overloads. The example's `OverloadedDerived` makes the base `speak()` and `speak(int)` visible alongside `speak(string)`.

### Inheritance versus composition

Do not inherit solely to avoid duplicating a few lines. If an object **has** a helper or service rather than **is** a subtype of it, represent that relationship with a member (composition). Composition keeps the public contract smaller and avoids coupling the derived type to base-class assumptions. Inheritance is a good fit when substitutability is real and the shared interface is useful.

## 7. Runnable C++ example and expected output

The following complete program is [cpp/inheritance.cpp](./cpp/inheritance.cpp); the code block is the same file. It demonstrates multilevel and hierarchical inheritance, multiple inheritance, a virtual-base diamond, access modes, hiding, polymorphism, slicing, and constructor/destructor ordering.

```cpp
#include <iostream>
#include <string>

struct Entity {
    int x{7};
    Entity() { std::cout << "Entity constructed\n"; }
    virtual ~Entity() { std::cout << "Entity destroyed\n"; }
    virtual std::string kind() const { return "entity"; }
};

struct Person : public Entity {
    Person() { std::cout << "Person constructed\n"; }
    ~Person() override { std::cout << "Person destroyed\n"; }
};

struct Student : public Person {
    Student() { std::cout << "Student constructed\n"; }
    ~Student() override { std::cout << "Student destroyed\n"; }
    std::string kind() const override { return "student"; }
};

struct Vehicle { virtual ~Vehicle() = default; virtual std::string kind() const { return "vehicle"; } };
struct Car : public Vehicle { std::string kind() const override { return "car"; } };
struct Bike : public Vehicle { std::string kind() const override { return "bike"; } };
struct Truck : public Vehicle { std::string kind() const override { return "truck"; } };

struct Pet { virtual ~Pet() = default; };
struct GuideDog : public Student, public Pet {};

struct A { int x{42}; };
struct B : virtual public A {};
struct C : virtual public A {};
struct D : public B, public C {};

struct AccessBase {
public: int public_value{1};
protected: int protected_value{2};
private: int private_value{3};
};
struct PublicDerived : public AccessBase { int read() const { return public_value + protected_value; } };
struct ProtectedDerived : protected AccessBase { int read() const { return public_value + protected_value; } };
struct PrivateDerived : private AccessBase { int read() const { return public_value + protected_value; } };

struct OverloadedBase { void speak() const { std::cout << "base default\n"; } void speak(int n) const { std::cout << "base number " << n << '\n'; } };
struct OverloadedDerived : public OverloadedBase { using OverloadedBase::speak; void speak(const std::string& name) const { std::cout << "hello " << name << '\n'; } };

void describe(const Entity& value) { std::cout << "polymorphic kind: " << value.kind() << '\n'; }
void by_value(Entity value) { std::cout << "by value kind: " << value.kind() << '\n'; }

int main() {
    std::cout << "-- multilevel and polymorphism --\n";
    Student student;
    describe(student);
    by_value(student);
    std::cout << "-- hierarchy and multiple inheritance --\n";
    Car car; Bike bike; Truck truck;
    std::cout << car.kind() << ", " << bike.kind() << ", " << truck.kind() << '\n';
    GuideDog guide_dog;
    std::cout << "GuideDog is a Student and a Pet\n";
    std::cout << "-- diamond with virtual inheritance --\n";
    D diamond;
    std::cout << "shared A::x = " << diamond.x << '\n';
    std::cout << "-- access and name hiding --\n";
    PublicDerived pub; ProtectedDerived prot; PrivateDerived priv;
    std::cout << "derived reads: " << pub.read() << ", " << prot.read() << ", " << priv.read() << '\n';
    OverloadedDerived overload;
    overload.speak(); overload.speak(5); overload.speak("Ada");
}
```

Expected output:

```text
-- multilevel and polymorphism --
Entity constructed
Person constructed
Student constructed
polymorphic kind: student
Entity constructed
by value kind: entity
Entity destroyed
Student destroyed
Person destroyed
Entity destroyed
-- hierarchy and multiple inheritance --
car, bike, truck
Entity constructed
Person constructed
Student constructed
GuideDog is a Student and a Pet
-- diamond with virtual inheritance --
shared A::x = 42
-- access and name hiding --
derived reads: 3, 3, 3
base default
base number 5
hello Ada
Entity destroyed
Student destroyed
Person destroyed
Entity destroyed
```

## 8. Interview questions and answers

**What does inheritance model?** A specialization relationship: the derived type should be usable as the base where the base contract is expected. It can share implementation, but substitutability is the design test.

**Name the five common inheritance shapes.** Single, multilevel, hierarchical, multiple, and hybrid. Hybrid combines forms; a diamond is a common hybrid shape.

**Why is `d.x` ambiguous in a non-virtual C++ diamond?** The two paths each contain a distinct `A` subobject. `D` therefore has two candidates for `A::x`.

**What does virtual inheritance change?** It makes the shared virtual base a single subobject in the most-derived object. The most-derived constructor initializes it.

**Why make a polymorphic base destructor virtual?** Deleting a derived object through a base pointer must invoke the derived destructor and then base destructors safely.

**What is object slicing?** Copying a derived object into a base object by value discards derived state. Use references or pointers when dynamic type behavior must remain available.

**When choose composition?** When the relationship is “has-a,” or when sharing implementation does not imply substitutability.

## 9. Self-check

- [ ] Explain “is-a” and the substitutability promise in your own words.
- [ ] Draw all five inheritance shapes and give a sensible example of each.
- [ ] Explain why a non-virtual diamond contains two base subobjects and how virtual inheritance changes that.
- [ ] Recall how public, protected, and private inheritance transform accessible base members.
- [ ] State construction and destruction order without reversing either sequence.
- [ ] Identify slicing and choose a reference or pointer when polymorphism is needed.
- [ ] Explain method hiding and how `using Base::fn;` restores overload visibility.
- [ ] Decide whether a proposed relationship is inheritance (“is-a”) or composition (“has-a”).
- [ ] Describe Python's cooperative `super()` and C3 MRO at a high level.
