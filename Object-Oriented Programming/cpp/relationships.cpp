#include <iostream>
#include <memory>
#include <string>
#include <vector>

class Student {
public:
    explicit Student(std::string name) : name_(std::move(name)) {}
    const std::string& name() const { return name_; }
private:
    std::string name_;
};

// Association: both objects are independently owned; this pointer is non-owning.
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

// Aggregation: engine is created outside and shared; it outlives this car.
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

// Composition: heart is a value subobject, constructed and destroyed with Human.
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
