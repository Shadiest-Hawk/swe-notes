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
