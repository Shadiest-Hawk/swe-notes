# 00. Introduction to OOP, Procedural vs OOP & Classes and Objects
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/classes_and_objects.cpp](./cpp/classes_and_objects.cpp) | [python/classes_and_objects.py](./python/classes_and_objects.py)
> **Interview TL;DR:** OOP organizes a program around objects: units with state, behavior, and identity. A class defines the shape and operations of a kind of object; each object is a runtime instance with its own state. OOP keeps related data and operations together, which can help a growing domain model stay understandable. Procedural or functional code can be simpler and clearer for small, data-transforming tasks. Choose the organization that makes change and reasoning easiest.

## 1. Why organize programs around objects?

Imagine a college system that tracks students, courses, attendance, and results. In a small procedural program, one might keep student names in one array, marks in another, course IDs in a third, and write separate functions to print results, enroll students, and update attendance. Every function must remember that index 4 in each array describes the same student. Adding a field or feature means finding every place that assumes this arrangement. A mismatch can silently attach one student's result to another.

A `Student` object can keep a student's name and marks together, with operations that use that data. A `Course` can own its title and enrollment behavior. Related information has a clear home, and multiple students can be represented by multiple instances. This organization does not make design correct automatically, but it makes relationships visible.

## 2. What is OOP?

**Object-oriented programming (OOP)** is a way to organize software around objects. An object combines:

- **State:** the data it currently holds, usually called attributes or fields.
- **Behavior:** operations it can perform, usually called methods.
- **Identity:** which individual object it is, distinct from another object that happens to hold equal values.

For example, two cars may both be blue and moving at 30 km/h, yet remain two distinct cars. A method such as `brake` changes one car's state. OOP is a programming paradigm, not a requirement that every value or function be wrapped in a class.

## 3. Procedural and object-oriented approaches

| Concern | Procedural style | Object-oriented style |
|---|---|---|
| Main organizing unit | Procedures/functions that perform steps | Objects that group state and related behavior |
| Data handling | Often passed between functions or stored in shared structures | Stored as each object's state and used by its methods |
| Coupling risk | Many functions can depend on the layout of shared data | Callers can interact through object operations; poor designs can still be tightly coupled |
| Reuse | Reuse functions and compose them | Reuse objects and types; inheritance is one possible mechanism, not the only one |
| Growth | Can become hard to coordinate when state and operations are scattered | Can make domain boundaries clearer; too many classes can add indirection |
| Good fit | Small scripts, pipelines, numerical/data transformations, stateless operations | Long-lived domain entities with state, rules, and collaborating responsibilities |

Procedural and functional styles are not inferior. A short function that converts temperatures or transforms a list is often clearer than inventing a class for it. OOP tends to help when an application has multiple entities whose state and rules evolve together. Many useful systems combine styles.

> ⚠️ **Trap:** OOP is not always better than a simple function or struct. Do not create a class just to make code appear object-oriented.

## 4. Class versus object

A **class** is a definition or type: it describes which data and operations instances have. An **object** is a particular runtime instance created from that definition. In the example, `Student` is the type; `student` is one instance. Another `Student` can hold different values.

In C++, declaring a class definition does not allocate storage for an instance's member fields. Each object has its own non-static data members. A local object typically has automatic storage duration (commonly called “stack allocated”); dynamically allocated objects can be owned with `std::unique_ptr` from `std::make_unique` (the object is dynamically allocated, commonly on the heap). Member function code is generally stored once in the program's code/text segment, not copied into every object. A non-static member function receives an implicit `this` pointer identifying the object it operates on. Exact physical placement is an implementation detail, but this model is useful for understanding ordinary C++ programs.

> ⚠️ **Trap:** A class is not an object. Defining `Student` describes a type; constructing `Student student{...};` creates an instance.

> ⚠️ **Trap:** “Stack versus heap” describes storage duration/allocation strategy, not whether an object has a class. Both local and dynamically allocated instances have the same type and methods. Prefer RAII owners such as `std::unique_ptr` over raw `new` in ordinary code.

## 5. Walkthrough: Student and Car

The runnable program below first prints a student result using a standalone procedural function. It then prints the same data through a `Student` instance. Both approaches can work; the class version associates the operation with the student state it uses.

Next, a `Car` instance starts at speed zero. Calling `accelerate(30)` changes that particular car's speed to 30, and `describe()` reports it. Braking by 10 changes it to 20. A second `Car` would have independent state. Finally, a dynamically owned `Student` demonstrates that a heap-allocated object is still an ordinary instance of `Student`.

```cpp
#include <iostream>
#include <memory>
#include <string>

struct Student {
    std::string name;
    int marks{};

    void printResult() const {
        std::cout << name << " scored " << marks << '\n';
    }
};

struct Car {
    std::string model;
    int speed{};

    void accelerate(int amount) { speed += amount; }
    void brake(int amount) { speed = speed > amount ? speed - amount : 0; }
    void describe() const {
        std::cout << model << " speed: " << speed << " km/h\n";
    }
};

// Procedural representation: related data and operations are separate.
void printStudent(const std::string& name, int marks) {
    std::cout << name << " scored " << marks << '\n';
}

int main() {
    printStudent("Asha", 90);

    Student student{"Asha", 90};
    student.printResult();

    Car car{"Comet", 0};
    car.accelerate(30);
    car.describe();
    car.brake(10);
    car.describe();

    auto heapStudent = std::make_unique<Student>(Student{"Ravi", 85});
    heapStudent->printResult();
}
```

Expected output:

```text
Asha scored 90
Asha scored 90
Comet speed: 30 km/h
Comet speed: 20 km/h
Ravi scored 85
```

The Python equivalent in the linked file performs the same scenarios and produces the same output. Python objects are created at runtime and variables refer to objects; Python does not expose C++'s stack/heap distinction in the same way.

## 6. The four pillars: a preview

**Encapsulation** keeps an object's state and the rules for changing it together, while controlling access so invalid changes can be prevented. **Abstraction** presents the useful operations and hides implementation detail. **Inheritance** lets a type derive behavior or structure from another type when the relationship genuinely represents a subtype. **Polymorphism** lets code work through a shared interface while different concrete types provide different behavior. These ideas are developed in modules 01–04: Encapsulation, Abstraction, Inheritance, and Polymorphism.

## 7. When OOP helps—and when it gets in the way

OOP is useful when a domain has recognizable entities with identity, evolving state, and rules that belong with that state: a reservation, bank account, game character, or course enrollment. Types can clarify ownership and provide boundaries for changes. It is also useful when multiple implementations should be used through a common interface.

Keep the design proportional. A class for every noun, deep inheritance trees, tiny wrapper objects with no meaningful responsibility, or global managers that own everything can make code harder to follow. Use plain data structures and functions where they express the problem directly. Favor composition (objects collaborating through contained parts) when inheritance does not describe a true “is-a” relationship.

## 8. Interview questions and self-check

**What is OOP?** A programming paradigm that organizes software around objects combining state, behavior, and identity.

**How does a class differ from an object?** A class defines a type; an object is one runtime instance of that type with its own state.

**Where do C++ member functions live?** Their code is generally stored once, while each object stores its own non-static data. A non-static function receives an implicit `this` pointer for the current instance.

**Is OOP always preferable to procedural programming?** No. Functions and data transformations are often clearest for small or stateless tasks; OOP helps organize systems with stateful entities and related rules.

**Self-check — cover the explanations above and recall:**

- Explain why parallel arrays and scattered functions become fragile as student features grow.
- Name an object's state, behavior, and identity in the `Car` example.
- Explain why a class definition alone does not create a C++ instance.
- Compare a local C++ object with one owned by `std::unique_ptr`.
- Give one case where procedural or functional code is a better fit.
- Summarize the intuition behind all four OOP pillars.
