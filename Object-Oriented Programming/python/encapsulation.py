class BankAccount:
    def __init__(self, owner: str, opening_balance_cents: int = 0) -> None:
        if opening_balance_cents < 0:
            raise ValueError("opening balance cannot be negative")
        self._owner = owner
        self.__balance_cents = opening_balance_cents
        self.__audit_log = ["account opened"]

    @property
    def balance_cents(self) -> int:
        return self.__balance_cents

    @property
    def audit_entries(self) -> int:
        return len(self.__audit_log)

    def deposit(self, cents: int) -> None:
        if cents <= 0:
            raise ValueError("deposit must be positive")
        self.__balance_cents += cents
        self.__audit_log.append("deposit")

    def withdraw(self, cents: int) -> None:
        if cents <= 0:
            raise ValueError("withdrawal must be positive")
        if cents > self.__balance_cents:
            raise ValueError("insufficient funds")
        self.__balance_cents -= cents
        self.__audit_log.append("withdrawal")


class ProtectedExample:
    def __init__(self) -> None:
        self._value = 7


class DerivedExample(ProtectedExample):
    def read(self) -> int:
        return self._value


class PublicByDefault:
    value = 1


def main() -> None:
    account = BankAccount("Ari", 10000)
    account.deposit(2500)
    account.withdraw(3000)
    print(f"Balance (cents): {account.balance_cents}")
    print(f"Audit entries: {account.audit_entries}")
    try:
        account.withdraw(20000)
    except ValueError as error:
        print(f"Rejected: {error}")
    print(f"Derived protected value: {DerivedExample().read()}")
    print(f"struct public default: {PublicByDefault.value}")


if __name__ == "__main__":
    main()
