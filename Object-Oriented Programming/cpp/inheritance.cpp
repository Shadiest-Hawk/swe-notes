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
