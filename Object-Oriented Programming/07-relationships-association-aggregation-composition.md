# 07. Object Relationships: Association, Aggregation & Composition
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/relationships.cpp](./cpp/relationships.cpp) | [python/relationships.py](./python/relationships.py)
> **Interview TL;DR:** Inheritance models “is-a”; association models independent objects that collaborate (“uses-a”); aggregation is a weak whole–part relationship where a part lives independently; composition is exclusive ownership where a part’s lifetime belongs to its whole. Choose composition or interfaces for replaceable behavior, and make ownership/lifetime explicit.

## 1. Relationships model collaboration

Objects rarely work alone. A teacher teaches students, a car uses an engine, and a human has a heart. These are different relationships, with different ownership and lifetime consequences.

**Inheritance** says a subtype *is a* kind of its base type: a `Circle` is a `Shape`. The subtype inherits a contract and may be used where the base is expected. **Has-a** describes a whole containing or referring to a part. **Uses-a** describes collaboration without containment. Relationships should express the domain, not merely provide a shortcut to reuse code.

## 2. Association: independent peers

**Association** is a general connection between objects that collaborate. A doctor treats patients; a teacher teaches students. Neither necessarily owns the other. Both can exist before, during, and after the relationship. Cardinality describes how many objects participate: 1:1, 1:N, or M:N. For example, a teacher can teach many students and a student can learn from many teachers (M:N).

In C++, an association can be a function parameter/reference, a non-owning pointer, a `std::reference_wrapper`, or an ID used to look up the other object. A reference parameter makes the non-owning use clear for the duration of a call. A stored raw pointer does not extend lifetime; ensure its target remains alive, clear/rebind it when needed, or store stable IDs and resolve them safely.

## 3. Aggregation: weak whole–part

**Aggregation** is a whole–part relationship with weak/shared ownership. The part is created outside the whole, can be passed in or shared/swapped, and survives the whole. A department may refer to professors employed by the institution; removing the department does not destroy the professors. UML uses a **hollow diamond** at the whole end.

C++ can represent aggregation with an injected reference or pointer when lifetime is managed elsewhere. Use `std::shared_ptr` only when the whole genuinely shares responsibility for keeping the part alive. A raw pointer or reference is non-owning and can dangle if the external owner destroys the part too soon.

## 4. Composition: strong whole–part

**Composition** is exclusive ownership: the whole controls the part’s lifetime, and the part is destroyed with it. A book owns its pages; a human owns its heart in a simplified model. UML uses a **filled diamond** at the whole end.

Use a direct value member such as `Heart heart_;` or `std::vector<Page>` when the part naturally exists as a subobject. Use `std::unique_ptr<Heart>` when exclusive ownership is still intended but the part needs dynamic allocation or incomplete-type hiding. A composed part should not be shared as though it had an independent owner.

## 5. Runnable lifetime demonstration

The complete examples are linked above. The C++ code below is copied from `cpp/relationships.cpp` and is intended to compile as one file with C++20. Association uses an independent student and teacher; aggregation injects an externally created, shared engine; composition embeds a heart by value.

```cpp
#include <iostream>
#include <memory>
#include <string>
#include <utility>

class Student {
public:
    explicit Student(std::string name) : name_(std::move(name)) {}
    const std::string& name() const { return name_; }
private:
    std::string name_;
};
class Teacher {
public:
    explicit Teacher(std::string name) : name_(std::move(name)) {}
    void teach(const Student& student) const {
        std::cout << name_ << " teaches " << student.name() << '\n';
    }
private:
    std::string name_;
};
class Engine {
public:
    explicit Engine(std::string label) : label_(std::move(label)) { std::cout << "Engine " << label_ << " created\n"; }
    ~Engine() { std::cout << "Engine " << label_ << " destroyed\n"; }
    void start() const { std::cout << "Engine " << label_ << " starts\n"; }
private:
    std::string label_;
};
class Car {
public:
    explicit Car(std::shared_ptr<Engine> engine) : engine_(std::move(engine)) { std::cout << "Car created\n"; }
    ~Car() { std::cout << "Car destroyed\n"; }
    void start() const { engine_->start(); }
private:
    std::shared_ptr<Engine> engine_;
};
class Heart {
public:
    Heart() { std::cout << "Heart created\n"; }
    ~Heart() { std::cout << "Heart destroyed\n"; }
    void beat() const { std::cout << "Heart beats\n"; }
};
class Human {
public:
    Human() { std::cout << "Human created\n"; }
    ~Human() { std::cout << "Human destroyed\n"; }
    void live() const { heart_.beat(); }
private:
    Heart heart_;
};
int main() {
    std::cout << "-- Association --\n";
    Student student("Asha");
    Teacher teacher("Mira");
    teacher.teach(student);
    std::cout << "-- Aggregation --\n";
    auto engine = std::make_shared<Engine>("E1");
    {
        Car car(engine);
        car.start();
    }
    std::cout << "Engine remains after Car\n";
    engine.reset();
    std::cout << "-- Composition --\n";
    {
        Human human;
        human.live();
    }
}
```

Expected output:

```text
-- Association --
Mira teaches Asha
-- Aggregation --
Engine E1 created
Car created
Engine E1 starts
Car destroyed
Engine remains after Car
Engine E1 destroyed
-- Composition --
Heart created
Human created
Heart beats
Human destroyed
Heart destroyed
```

The `std::shared_ptr` is deliberately held by both the external variable and the car: destroying the car releases only its share. The engine is destroyed only after `engine.reset()` releases the final owner. In a real design, injected references/non-owning handles may better communicate externally managed lifetimes; the key is that the part survives the aggregate.

> ⚠️ **Trap:** In interviews, aggregation and composition are often distinguished by ownership and lifetime, not by whether one class has a field. Ask who creates the part, who may share it, and who destroys it.
>
> ⚠️ **Trap:** Association and aggregation pointers/references can dangle if the target dies first. Establish an owner, use a safe handle/ID, or choose shared ownership only when shared lifetime is truly intended.

## 6. Side-by-side comparison

| Relationship | Ownership | Dependency | Lifetime | UML symbol | Typical C++ representation | Classic example |
|---|---|---|---|---|---|---|
| Association | None | Collaborators know/use each other | Independent | Plain line | Reference parameter, non-owning pointer, `reference_wrapper`, ID | Teacher–Student |
| Aggregation | Weak/shared | Whole refers to a separately managed part | Part survives whole | Hollow diamond at whole | Injected reference/pointer; `shared_ptr` for shared ownership | Department–Professor |
| Composition | Exclusive | Whole controls contained part | Part dies with whole | Filled diamond at whole | Value member/container or `unique_ptr` | Book–Pages |
| Inheritance | Base/subtype | Subtype depends on base contract | Subobject lifetime tied to derived instance | Hollow triangle | `class Circle : public Shape` | Circle–Shape |

**Memory trick:** Association collaborates; aggregation borrows/shares; composition owns and ends with the whole.

> ⚠️ **Trap:** The word “has” alone does not establish aggregation or composition. A `Car` may own an engine exclusively, refer to a fleet-shared engine resource, or merely use an engine service. Specify the actual domain ownership and lifetime. UML labels do not decide your C++ ownership policy.

## 7. Composition over inheritance

Prefer composition when a type needs a capability rather than a subtype relationship. Inheriting from a class just to reuse one helper method exposes base behavior and constraints that the derived type may not truly satisfy. Deep inheritance hierarchies make changes ripple through subclasses, can create fragile overrides, and make behavior difficult to vary.

Instead, give an object collaborators through small interfaces and compose the behavior it needs. A `PaymentProcessor` can hold a `PaymentMethod` interface; swapping a card method for a wallet method at runtime is a Strategy pattern. The processor depends on the capability contract, and each strategy can change independently. Use inheritance when substitutability is real and the base contract is sound—not as a general code-reuse mechanism.

## 8. Interview Q&A

**Q: What is the core difference between aggregation and composition?** Ownership strength and lifetime. In composition the whole exclusively owns the part, which ends with it. In aggregation the part is independently managed and can outlive the whole.

**Q: Is a `shared_ptr` always aggregation?** No. It expresses shared lifetime ownership. Whether that models aggregation depends on the domain. Avoid shared ownership when one clear owner is enough.

**Q: Are raw pointers always wrong?** No. A raw pointer can be a useful non-owning observer, but document/encode its lifetime assumptions and prevent use after destruction. Prefer references when null is not valid and the relationship is short-lived.

**Q: How do you represent many-to-many association?** Maintain links/IDs in both directions or use a relationship object/table, while defining who updates the links and how stale references are prevented.

**Q: When should you choose inheritance?** When the derived object truly satisfies the base type’s behavioral contract and clients can safely substitute it. For optional or replaceable capabilities, composition plus an interface is usually more flexible.

## 9. Self-check

- [ ] I can distinguish “is-a” inheritance from “uses-a” association and “has-a” relationships.
- [ ] I can explain independent lifetimes in association and the 1:1, 1:N, M:N cardinalities.
- [ ] I can explain aggregation’s external/shared part and hollow diamond.
- [ ] I can explain composition’s exclusive ownership, destruction order, and filled diamond.
- [ ] I can identify dangling pointer/reference risks and name safer lifetime strategies.
- [ ] I can choose value, `unique_ptr`, or `shared_ptr` based on ownership rather than habit.
- [ ] I can explain why composition plus interfaces supports runtime-swappable behavior.
