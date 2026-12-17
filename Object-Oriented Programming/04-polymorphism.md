# 04. Polymorphism
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/polymorphism.cpp](./cpp/polymorphism.cpp) | [python/polymorphism.py](./python/polymorphism.py)
> **Interview TL;DR:** Polymorphism means one interface can represent multiple behaviors. Overloads and templates are resolved at compile time; virtual calls choose the override from the object's runtime type. In C++, use `override` to catch signature mistakes and a virtual base destructor when deleting derived objects through base pointers.

## 1. The idea

**Polymorphism** means “many forms.” A caller uses a general name or type, while the concrete value decides the behavior. A function accepting `Shape&` can work with circles and squares; it need not branch on every shape type. This keeps callers focused on a stable contract and lets new implementations participate.

## 2. Compile-time polymorphism

The compiler selects an implementation using types and arguments known at compile time. This is also called static or early binding.

### Function overloading

Functions may share a name when their parameter count or types differ. The compiler chooses the best viable match. A return type alone cannot distinguish calls: `f(2)` provides no way to tell which return type the caller wants.

> ⚠️ **Trap:** Default arguments can make overloads ambiguous. For example, overloads `f(int)` and `f(int, int = 0)` both accept `f(1)`; avoid this API shape.

### Operator overloading

C++ lets user-defined types give existing operators meaningful behavior, such as vector addition and stream output. Keep the meaning intuitive. You cannot create new operator tokens, change precedence or arity, or overload operators for only built-in operand types. Operators such as `.`, `::`, `.*`, and `?:` cannot be overloaded.

### Templates

A template describes a family of functions or classes. The compiler instantiates the needed form for concrete types, so this parametric polymorphism is generally resolved at compile time.

### Complete runnable C++ example

The following listing matches [cpp/polymorphism.cpp](./cpp/polymorphism.cpp) verbatim (Python equivalent: [python/polymorphism.py](./python/polymorphism.py)). It demonstrates function overloading, templates, operator overloading, and runtime virtual dispatch:

```cpp
#include <iostream>
#include <string_view>

struct Vector2D {
    double x, y;
    Vector2D operator+(const Vector2D& other) const { return {x + other.x, y + other.y}; }
    friend std::ostream& operator<<(std::ostream& out, const Vector2D& v) { return out << '(' << v.x << ", " << v.y << ')'; }
};

void describe(int value) { std::cout << "integer: " << value << '\n'; }
void describe(std::string_view value) { std::cout << "text: " << value << '\n'; }
template <typename T> T twice(const T& value) { return value + value; }

struct Shape {
    virtual ~Shape() = default;
    virtual double area() const { return 0.0; }
    virtual std::string_view name() const { return "Shape"; }
};
struct Circle final : Shape {
    explicit Circle(double r) : radius(r) {}
    double area() const override { return 3.14159 * radius * radius; }
    std::string_view name() const override { return "Circle"; }
    double radius;
};
struct Square : Shape {
    explicit Square(double s) : side(s) {}
    double area() const override { return side * side; }
    double side;
};

int main() {
    describe(7); describe("hello");
    std::cout << "twice: " << twice(4) << '\n';
    std::cout << "vector sum: " << Vector2D{1, 2} + Vector2D{3, 4} << '\n';
    Circle circle{2}; Square square{3};
    Shape* shapes[] = {&circle, &square};
    for (const Shape* shape : shapes)
        std::cout << shape->name() << " area: " << shape->area() << '\n';
}
```

Notice in `Square`: it overrides `area()` (so `Square`'s area is `9`), while inheriting `Shape::name()` (so `shape->name()` prints `"Shape"`). Expected output:

```text
integer: 7
text: hello
twice: 8
vector sum: (4, 6)
Circle area: 12.5664
Shape area: 9
```

## 3. Runtime polymorphism in C++

A derived class overrides a base virtual method with the same signature. Calling through a base pointer or reference dispatches to the final overrider for the actual object. `override` asks the compiler to verify the match. `final` can mark a virtual method that cannot be overridden further, or a class that cannot be derived from.

Without `virtual`, a call through a base pointer/reference is statically bound from that declared type, even when it points to a derived object.

> ⚠️ **Trap:** A base pointer to a derived object does not make a non-virtual method dynamically dispatched. The base implementation is called.

### Dispatch under the hood

A common implementation gives each polymorphic object a hidden `vptr`, pointing to a class `vtable` of virtual function addresses. The exact layout is compiler/ABI-specific, but the model explains dispatch:

```text
Circle object                         Shape vtable
+----------------------+              +-------------------+
| vptr ------------------------------>| area -> Shape::area|
| radius               |              | name -> Shape::name|
+----------------------+              +-------------------+
                                           ^
                                           | Circle vptr instead points to
                                           | Circle's table: Circle::area/name
```

This typically costs one pointer per object and one pointer indirection for a virtual call, plus table storage per class. Compilers may optimize calls when the concrete type is known.

### Virtual destructors

Deleting a derived object through `Base*` requires a virtual base destructor. Otherwise behavior is undefined; the derived destructor may not run, so owned resources can leak. If a class is intended for polymorphic deletion, declare `virtual ~Base() = default;`.

> ⚠️ **Trap:** A virtual call made from a constructor or destructor does not dispatch to a more-derived override whose construction/destruction has not begun or has already ended. Such calls dispatch within the current class stage; do not use them to initialize derived behavior.

## 4. Python comparison

Python uses runtime method lookup: calling a method on an object chooses its implementation dynamically. Duck typing means code can accept any object that supports the operations it uses, without requiring a declared common base class. Python does not have C++-style signature overloading; default arguments, `*args`, or `functools.singledispatch` can handle alternative call patterns. Operator methods such as `__add__` customize operators.

## 5. Compile time vs runtime

| Aspect | Compile-time | Runtime |
|---|---|---|
| Selection | Compiler from argument/type information | Actual object's dynamic type |
| Typical C++ forms | Overloads, templates, operators | Virtual overrides |
| Binding | Early/static | Late/dynamic |
| Trade-off | Often simple and optimizable | Flexible extensibility; dispatch indirection |

## 6. Interview Q&A

**Why can't functions overload by return type?** The call's arguments do not identify which return value is wanted, and many calls ignore the result entirely.

**Why write `override`?** It turns a typo or mismatched signature into a compile error instead of silently creating a different method.

**When does a virtual destructor matter?** When objects may be destroyed through a pointer to a polymorphic base.

**Does every virtual call require a vtable?** That is a common implementation model, not a language-mandated representation.

## 7. Self-check

- [ ] Explain one interface with multiple concrete behaviors.
- [ ] Distinguish overload resolution from virtual dispatch.
- [ ] Explain return-type-only and default-argument overload traps.
- [ ] Describe `virtual`, `override`, and `final`.
- [ ] Predict a base call with and without `virtual`.
- [ ] Draw the vptr/vtable relationship and state its typical costs.
- [ ] Explain virtual destruction and constructor/destructor dispatch limits.
- [ ] Describe Python duck typing and its alternatives to overloads.
