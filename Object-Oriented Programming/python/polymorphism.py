from functools import singledispatch

@singledispatch
def describe(value):
    print(f"value: {value}")

@describe.register
def _(value: int):
    print(f"integer: {value}")

@describe.register
def _(value: str):
    print(f"text: {value}")

class Vector2D:
    def __init__(self, x, y): self.x, self.y = x, y
    def __add__(self, other): return Vector2D(self.x + other.x, self.y + other.y)
    def __str__(self): return f"({self.x}, {self.y})"

class Shape:
    def area(self): return 0
    def name(self): return "Shape"

class Circle(Shape):
    def __init__(self, radius): self.radius = radius
    def area(self): return 3.14159 * self.radius ** 2
    def name(self): return "Circle"

class Square(Shape):
    def __init__(self, side): self.side = side
    def area(self): return self.side ** 2

def twice(value): return value + value

def show(shape):
    area = shape.area()
    formatted = f"{area:.4f}" if isinstance(area, float) else str(area)
    print(f"{shape.name()} area: {formatted}")

if __name__ == "__main__":
    describe(7); describe("hello")
    print("twice:", twice(4))
    print("vector sum:", Vector2D(1, 2) + Vector2D(3, 4))
    for shape in (Circle(2), Square(3)): show(shape)
