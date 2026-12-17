"""Python equivalent of the C++ role-based user and course access example."""
from abc import ABC, abstractmethod


class AuditLogger:
    def record(self, message: str) -> None:
        print(f"audit: {message}")


class Authenticatable(ABC):
    @abstractmethod
    def authenticate(self, token: str) -> bool: ...


class Notifier(ABC):
    @abstractmethod
    def notify(self, message: str) -> None: ...


class User(Authenticatable, ABC):
    _next_id = 1
    _active_users = 0

    def __init__(self, name: str, token: str, logger: AuditLogger) -> None:
        if not name or not token:
            raise ValueError("name and token cannot be empty")
        self._id = User._next_id
        User._next_id += 1
        self._name, self.__token, self._logger = name, token, logger
        User._active_users += 1
        logger.record(f"created user {self._id}")

    @property
    def id(self) -> int:
        return self._id

    @property
    def name(self) -> str:
        return self._name

    @property
    def active_users(cls) -> int:
        return User._active_users

    def authenticate(self, token: str) -> bool:
        return token == self.__token

    @abstractmethod
    def can_access(self, course: str) -> bool: ...

    def __del__(self) -> None:
        User._active_users -= 1


class Member(User, Notifier):
    def can_access(self, course: str) -> bool:
        return course == "C++"

    def notify(self, message: str) -> None:
        print(f"member {self.name}: {message}")


class Admin(User, Notifier):
    def can_access(self, course: str) -> bool:
        return True

    def notify(self, message: str) -> None:
        print(f"admin {self.name}: {message}")


class SystemRegistry:
    """Owns user references; keeps a non-owning shared logger reference."""
    def __init__(self, logger: AuditLogger) -> None:
        self._logger = logger
        self._users: list[User] = []

    def add(self, user: User) -> None:
        self._logger.record(f"registered user {user.id}")
        self._users.append(user)

    def show_access(self, course: str) -> None:
        for user in self._users:
            result = "granted" if user.can_access(course) else "denied"
            print(f"{user.name} access to {course}: {result}")

    def notify_all(self, message: str) -> None:
        for user in self._users:
            user.notify(message)

    def authenticate(self, user_id: int, token: str) -> bool:
        return next((u.authenticate(token) for u in self._users if u.id == user_id), False)

    def close(self) -> None:
        self._users.clear()


def main() -> None:
    logger = AuditLogger()
    registry = SystemRegistry(logger)
    member, admin = Member("Asha", "m-secret", logger), Admin("Ravi", "a-secret", logger)
    member_id = member.id
    registry.add(member)
    registry.add(admin)
    print(f"active users: {User._active_users}")
    print(f"Asha authenticated: {'yes' if registry.authenticate(member_id, 'm-secret') else 'no'}")
    registry.show_access("C++")
    registry.notify_all("Course access updated")
    del member, admin
    registry.close()
    print(f"active users after registry: {User._active_users}")


if __name__ == "__main__":
    main()
