"""Python counterpart to the static and class member examples."""


class Counter:
    active_count = 0

    def __init__(self):
        type(self).active_count += 1

    def close(self):
        type(self).active_count -= 1

    @classmethod
    def count(cls):
        return cls.active_count


class Config:
    max_retries = 3


class User:
    def __init__(self, name, is_admin=False):
        self.name = name
        self._is_admin = is_admin

    @classmethod
    def create_admin(cls, name):
        return cls(name, is_admin=True)

    @staticmethod
    def valid_name(name):
        return bool(name)

    @property
    def is_admin(self):
        return self._is_admin


class Report:
    def __init__(self, value):
        self.value = value

    @property
    def cached_value(self):
        if not hasattr(self, "_cached_value"):
            self._cached_value = self.value * self.value
        return self._cached_value


class SharedItems:
    items = []  # Shared by every instance: a classic mutable class attribute trap.


class InstanceItems:
    items = []

    def __init__(self):
        self.items = []  # Shadows the class attribute with per-instance state.


def main():
    print(f"Counter before objects: {Counter.count()}")
    first = Counter()
    second = Counter()
    print(f"Counter with two objects: {Counter.count()}")
    first.close()
    second.close()
    print(f"Counter after objects: {Counter.count()}")
    print(f"Maximum retries: {Config.max_retries}")

    admin = User.create_admin("Ada")
    print(f"Admin: {admin.name}, {str(admin.is_admin).lower()}")
    print(f"Valid name: {str(User.valid_name(admin.name)).lower()}")

    report = Report(7)
    print(f"Report value: {report.value}")
    print(f"Cached square: {report.cached_value}")

    shared_a = SharedItems()
    shared_b = SharedItems()
    shared_a.items.append("shared")
    print(f"Shared class attribute: {shared_b.items}")

    own_a = InstanceItems()
    own_b = InstanceItems()
    own_a.items.append("private")
    print(f"Shadowed instance attributes: {own_a.items} / {own_b.items}")


if __name__ == "__main__":
    main()
