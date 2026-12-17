"""Procedural and object-oriented representations of the same examples."""


class Student:
    def __init__(self, name: str, marks: int) -> None:
        self.name = name
        self.marks = marks

    def print_result(self) -> None:
        print(f"{self.name} scored {self.marks}")


class Car:
    def __init__(self, model: str, speed: int = 0) -> None:
        self.model = model
        self.speed = speed

    def accelerate(self, amount: int) -> None:
        self.speed += amount

    def brake(self, amount: int) -> None:
        self.speed = max(0, self.speed - amount)

    def describe(self) -> None:
        print(f"{self.model} speed: {self.speed} km/h")


def print_student(name: str, marks: int) -> None:
    print(f"{name} scored {marks}")


def main() -> None:
    print_student("Asha", 90)

    student = Student("Asha", 90)
    student.print_result()

    car = Car("Comet")
    car.accelerate(30)
    car.describe()
    car.brake(10)
    car.describe()

    heap_student = Student("Ravi", 85)
    heap_student.print_result()


if __name__ == "__main__":
    main()
