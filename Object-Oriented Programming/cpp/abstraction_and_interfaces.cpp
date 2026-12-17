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
