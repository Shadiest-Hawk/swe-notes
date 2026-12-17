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
