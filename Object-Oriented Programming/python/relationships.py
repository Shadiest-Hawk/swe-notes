"""Association, aggregation, and composition with visible lifetime behavior."""


class Student:
    def __init__(self, name: str) -> None:
        self.name = name


class Teacher:
    def __init__(self, name: str) -> None:
        self.name = name

    def teach(self, student: Student) -> None:
        print(f"{self.name} teaches {student.name}")


class Engine:
    def __init__(self, label: str) -> None:
        self.label = label
        print(f"Engine {self.label} created")

    def __del__(self) -> None:
        print(f"Engine {self.label} destroyed")

    def start(self) -> None:
        print(f"Engine {self.label} starts")


class Car:
    """Aggregation: retain a separately created engine reference."""
    def __init__(self, engine: Engine) -> None:
        self.engine = engine
        print("Car created")

    def __del__(self) -> None:
        print("Car destroyed")

    def start(self) -> None:
        self.engine.start()


class Heart:
    def __init__(self) -> None:
        print("Heart created")

    def __del__(self) -> None:
        print("Heart destroyed")

    def beat(self) -> None:
        print("Heart beats")


class Human:
    """Composition: create and retain the heart as an internal part."""
    def __init__(self) -> None:
        self.heart = Heart()
        print("Human created")

    def __del__(self) -> None:
        print("Human destroyed")

    def live(self) -> None:
        self.heart.beat()


def main() -> None:
    print("-- Association --")
    student = Student("Asha")
    teacher = Teacher("Mira")
    teacher.teach(student)

    print("-- Aggregation --")
    engine = Engine("E1")
    car = Car(engine)
    car.start()
    del car
    print("Engine remains after Car")
    del engine

    print("-- Composition --")
    human = Human()
    human.live()
    del human


if __name__ == "__main__":
    main()
