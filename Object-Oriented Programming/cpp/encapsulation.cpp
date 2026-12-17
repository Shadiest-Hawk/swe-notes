#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

class BankAccount {
private:
    std::string owner_;
    int balance_cents_{};
    std::vector<std::string> audit_log_;

public:
    explicit BankAccount(std::string owner, int opening_balance_cents = 0)
        : owner_(std::move(owner)) {
        if (opening_balance_cents < 0) {
            throw std::invalid_argument("opening balance cannot be negative");
        }
        balance_cents_ = opening_balance_cents;
        audit_log_.push_back("account opened");
    }

    int balance_cents() const { return balance_cents_; }
    std::size_t audit_entries() const { return audit_log_.size(); }

    void deposit(int cents) {
        if (cents <= 0) throw std::invalid_argument("deposit must be positive");
        balance_cents_ += cents;
        audit_log_.push_back("deposit");
    }

    void withdraw(int cents) {
        if (cents <= 0) throw std::invalid_argument("withdrawal must be positive");
        if (cents > balance_cents_) throw std::invalid_argument("insufficient funds");
        balance_cents_ -= cents;
        audit_log_.push_back("withdrawal");
    }
};

class ProtectedExample {
protected:
    int value{7};
};
class DerivedExample : public ProtectedExample {
public:
    int read() const { return value; }
};

struct PublicByDefault { int value{1}; };
class PrivateByDefault { int value{2}; };

int main() {
    BankAccount account("Ari", 10000);
    account.deposit(2500);
    account.withdraw(3000);
    std::cout << "Balance (cents): " << account.balance_cents() << '\n';
    std::cout << "Audit entries: " << account.audit_entries() << '\n';
    try { account.withdraw(20000); }
    catch (const std::invalid_argument& error) { std::cout << "Rejected: " << error.what() << '\n'; }
    std::cout << "Derived protected value: " << DerivedExample{}.read() << '\n';
    std::cout << "struct public default: " << PublicByDefault{}.value << '\n';
    // PrivateByDefault{}.value is intentionally inaccessible outside its class.
}
