"""Runnable counterparts to the inheritance examples in the study notes."""

class Entity:
    def __init__(self):
        print("Entity constructed")

    def kind(self):
        return "entity"


class Person(Entity):
    def __init__(self):
        super().__init__()
        print("Person constructed")


class Student(Person):
    def __init__(self):
        super().__init__()
        print("Student constructed")

    def kind(self):
        return "student"


class Vehicle:
    def kind(self):
        return "vehicle"


class Car(Vehicle):
    def kind(self):
        return "car"


class Bike(Vehicle):
    def kind(self):
        return "bike"


class Truck(Vehicle):
    def kind(self):
        return "truck"


class Pet:
    pass


class GuideDog(Student, Pet):
    pass


class A:
    def __init__(self):
        print("A constructed")

    def label(self):
        return "A"


class B(A):
    def __init__(self):
        super().__init__()
        print("B constructed")

    def label(self):
        return "B -> " + super().label()


class C(A):
    def __init__(self):
        super().__init__()
        print("C constructed")

    def label(self):
        return "C -> " + super().label()


class D(B, C):
    def __init__(self):
        super().__init__()
        print("D constructed")


def describe(value):
    print(f"polymorphic kind: {value.kind()}")


if __name__ == "__main__":
    print("-- multilevel and polymorphism --")
    student = Student()
    describe(student)
    print("-- hierarchy and multiple inheritance --")
    car, bike, truck = Car(), Bike(), Truck()
    print(f"{car.kind()}, {bike.kind()}, {truck.kind()}")
    guide_dog = GuideDog()
    print("GuideDog is a Student and a Pet")
    print("-- diamond with C3 MRO --")
    diamond = D()
    print("MRO: " + " -> ".join(cls.__name__ for cls in D.__mro__))
    print("cooperative chain: " + diamond.label())
