from abc import ABC, abstractmethod
from typing import Protocol


class Shape(ABC):
    def __init__(self, color: str) -> None:
        self._color = color

    @abstractmethod
    def area(self) -> float: ...

    @abstractmethod
    def draw(self) -> None: ...

    def describe(self) -> None:
        print(f"{self._color} shape, area={self.area():.4f}")


class Circle(Shape):
    def __init__(self, color: str, radius: float) -> None:
        super().__init__(color)
        self._radius = radius

    def area(self) -> float:
        return 3.14159 * self._radius**2

    def draw(self) -> None:
        print("Draw circle")


class Drawable(Protocol):
    def draw(self) -> None: ...


class PaymentGateway(Protocol):
    def charge(self, amount: float) -> bool: ...


class Terminal:
    def draw(self) -> None:
        print("Draw terminal")

    def charge(self, amount: float) -> bool:
        print(f"Charge {amount:.0f}")
        return amount > 0


def main() -> None:
    shape: Shape = Circle("blue", 2.0)
    shape.describe()
    shape.draw()
    terminal = Terminal()
    drawable: Drawable = terminal
    gateway: PaymentGateway = terminal
    drawable.draw()
    print(f"Payment accepted: {str(gateway.charge(10.0)).lower()}")


if __name__ == "__main__":
    main()
