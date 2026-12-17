# 02. Abstraction, Abstract Classes & Interfaces
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/abstraction_and_interfaces.cpp](./cpp/abstraction_and_interfaces.cpp) | [python/abstraction_and_interfaces.py](./python/abstraction_and_interfaces.py)
> **Interview TL;DR:** Abstraction exposes the useful operations of a thing while hiding the details of how they work. An abstract class can define both shared implementation and required operations; an interface expresses a capability contract. Encapsulation protects state and invariants; abstraction shapes the caller-facing contract. They complement each other.

## 1. Abstraction: focus on what a caller needs

**Abstraction** presents a simple, meaningful contract and hides implementation complexity. A driver steers and presses pedals without managing combustion timing. An ATM exposes withdraw and balance operations without showing bank authorization, ledger, or network protocols. The caller depends on the operation and its guarantees, not its mechanism.

For shapes, a caller can ask `area()` or `draw()` without knowing whether the object is a circle or rectangle. This lets implementation change while callers continue to use the same contract.

Abstraction is useful when it reduces the knowledge callers need, creates a stable boundary, and allows different implementations behind the same operations. A good abstraction communicates what an operation does and relevant constraints, without exposing incidental machinery.

## 2. Abstraction and encapsulation

| Concept | Main concern | Example |
|---|---|---|
| **Encapsulation** | Bundle implementation with its state and restrict direct access so invariants stay valid | A bank account keeps its balance private and validates withdrawals |
| **Abstraction** | Choose a clear, higher-level contract that hides complexity from callers | A payment client calls `charge(amount)` without knowing the provider protocol |

Encapsulation protects the inside of an implementation. Abstraction determines the useful view presented outside. A private balance is encapsulation; a `withdraw()` operation is part of the abstraction. Encapsulation helps an abstraction remain safe and consistent.

> ⚠️ **Trap:** These terms are related, but not synonyms. “Hide data” describes encapsulation; “hide implementation complexity behind a useful contract” describes abstraction.

## 3. Abstract classes in C++

A class with at least one **pure virtual function** is abstract. The `= 0` marks an operation that the derived concrete type must implement:

```cpp
virtual double area() const = 0;
```

An abstract class cannot be instantiated because it has an operation with no complete implementation for an object of that exact class. A derived class that does not override every inherited pure virtual function remains abstract too. It can be instantiated only after all requirements are implemented.

Abstract does not mean “implementation-free.” A base can hold shared state, have a constructor, and implement ordinary methods. `Shape` can store color and provide `describe()`, while requiring each shape to provide `area()` and `draw()`. The base constructor initializes the shared portion of each derived object.

Use a **virtual destructor** when objects may be deleted through a base pointer. `virtual ~Shape() = default;` ensures destruction dispatches through the derived type, including cleanup of derived resources.

## 4. Interfaces and C++

An **interface** is a contract of operations a type promises to support. C++ has no dedicated `interface` keyword. A common convention is a class containing only pure virtual functions, no data members, and a public virtual destructor. A class can implement multiple such interfaces to express independent capabilities.

The example has `Drawable` and `PaymentGateway`; `Terminal` supports both. These interface bases add no state, so they avoid the data layout ambiguity associated with inheriting multiple stateful bases. Multiple inheritance still requires care if the interfaces share a common base or duplicate member names.

Python has no interface keyword either. `abc.ABC` and `@abstractmethod` provide runtime-enforced abstract base classes; `typing.Protocol` describes structural contracts for static type checkers. The Python example uses both approaches.

## 5. Abstract class vs interface

| Aspect | Abstract class | Interface-style contract |
|---|---|---|
| Methods | Abstract requirements and concrete shared methods | Usually required operations; implementations live in conforming types |
| State | May hold fields and protect invariants | Conventionally no instance state |
| Constructor | May initialize shared state | Typically no meaningful shared constructor |
| Multiple inheritance | Possible, but multiple stateful bases can create ambiguity | Multiple capability contracts are a natural fit |
| Use when | A related family shares behavior or state: an **is-a partial base** | Types promise a capability: a **can-do contract** |

C++ permits concrete methods in an interface-style class, but keeping it contract-only makes the role clear. These are design conventions, not language restrictions.

## 6. Runnable example and intended output

The following is the complete C++ file at [cpp/abstraction_and_interfaces.cpp](./cpp/abstraction_and_interfaces.cpp). Python equivalent: [python/abstraction_and_interfaces.py](./python/abstraction_and_interfaces.py).

```cpp
#include <iostream>
#include <memory>
#include <string>

class Shape {
public:
    explicit Shape(std::string color) : color_(std::move(color)) {}
    virtual ~Shape() = default;
    virtual double area() const = 0;
    virtual void draw() const = 0;
    void describe() const { std::cout << color_ << " shape, area=" << area() << '\n'; }
protected:
    std::string color_;
};

class Circle final : public Shape {
public:
    Circle(std::string color, double radius) : Shape(std::move(color)), radius_(radius) {}
    double area() const override { return 3.14159 * radius_ * radius_; }
    void draw() const override { std::cout << "Draw circle\n"; }
private:
    double radius_;
};

class Drawable {
public:
    virtual ~Drawable() = default;
    virtual void draw() const = 0;
};
class PaymentGateway {
public:
    virtual ~PaymentGateway() = default;
    virtual bool charge(double amount) const = 0;
};
class Terminal final : public Drawable, public PaymentGateway {
public:
    void draw() const override { std::cout << "Draw terminal\n"; }
    bool charge(double amount) const override {
        std::cout << "Charge " << amount << '\n'; return amount > 0;
    }
};

int main() {
    std::unique_ptr<Shape> shape = std::make_unique<Circle>("blue", 2.0);
    shape->describe();
    shape->draw();
    Terminal terminal;
    terminal.draw();
    const bool accepted = terminal.charge(10.0);
    std::cout << "Payment accepted: " << std::boolalpha << accepted << '\n';
}
```

Expected output:

```text
blue shape, area=12.5664
Draw circle
Draw terminal
Charge 10
Payment accepted: true
```

The `Shape` pointer demonstrates polymorphic use and safe base destruction. `Terminal` shows one concrete type meeting two capability contracts.

## 7. Interview questions and answers

**Why can’t an abstract class be instantiated?** Its contract includes at least one pure virtual operation with no complete implementation for that class. A concrete object must have every required operation defined.

**Can an abstract class have a constructor and fields?** Yes. Its constructor initializes the base portion of derived objects, and its concrete methods can use shared state.

**Why should an interface have a virtual destructor in C++?** If a derived object is deleted through an interface pointer, virtual destruction invokes the derived destructor and releases derived resources correctly.

**What if a derived class forgets an override?** It remains abstract if any inherited pure virtual function is unimplemented, so direct instantiation fails.

**Can a C++ class implement several interfaces?** Yes. Stateless interface-style bases model independent capabilities. Multiple stateful base classes need more careful design because their state and inheritance paths can be ambiguous.

**How do abstraction and encapsulation cooperate?** Abstraction exposes a small useful contract; encapsulation protects the state and rules that make its implementation correct.

## 8. Self-check

- [ ] Explain abstraction using the car, ATM, or shape example.
- [ ] Distinguish a hidden implementation from restricted access to state.
- [ ] Identify a pure virtual function and explain why the class is abstract.
- [ ] Explain how a derived class can remain abstract.
- [ ] Describe shared state, a constructor, and concrete behavior in an abstract base.
- [ ] Explain virtual destruction through a base pointer.
- [ ] Compare an abstract base with an interface-style capability contract.
- [ ] Explain why multiple stateless interfaces are simpler than multiple stateful bases.
