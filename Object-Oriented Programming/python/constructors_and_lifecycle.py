"""Python counterparts for the constructors and object lifecycle notes."""

from __future__ import annotations

import copy
import gc


class Student:
    def __init__(self, name: str = "Unnamed", marks: int = 0) -> None:
        self.name = name
        self.marks = marks

    def set_marks(self, marks: int) -> Student:
        self.marks = marks
        return self

    def print_result(self) -> None:
        print(f"{self.name} scored {self.marks}")


class Box:
    def __init__(self, values: list[int]) -> None:
        self.values = values


class ManagedResource:
    def __init__(self, label: str) -> None:
        self.label = label

    def __enter__(self) -> ManagedResource:
        print(f"acquire {self.label}")
        return self

    def __exit__(self, exc_type: object, exc_value: object, traceback: object) -> None:
        print(f"release {self.label}")


class TracedObject:
    def __del__(self) -> None:
        # Demonstration only: finalizer timing is not a resource-management guarantee.
        print("finalizer called (timing is implementation-dependent)")


def main() -> None:
    print("-- constructors and self --")
    default_student = Student()
    default_student.print_result()
    Student("Mira", 90).set_marks(95).print_result()

    print("-- shallow and deep copy --")
    original = Box([1, 2])
    shallow = copy.copy(original)
    deep = copy.deepcopy(original)
    shallow.values.append(3)
    print(f"copy values: {original.values}/{deep.values}")

    print("-- deterministic cleanup with with --")
    with ManagedResource("report.txt"):
        print("use report.txt")
    print("scope ended")

    print("-- garbage collection --")
    traced = TracedObject()
    del traced
    gc.collect()
    print("gc.collect requested")


if __name__ == "__main__":
    main()
