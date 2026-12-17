#include <iostream>
#include <mutex>
#include <string>
#include <utility>

class Counter {
public:
    inline static int active_count = 0;

    Counter() { ++active_count; }
    Counter(const Counter&) { ++active_count; }
    ~Counter() { --active_count; }

    static int count() { return active_count; }
};

class Config {
public:
    inline static constexpr int max_retries = 3;
};

class User {
public:
    const std::string name;
    const bool is_admin;

    User(std::string user_name, bool admin)
        : name(std::move(user_name)), is_admin(admin) {}

    static User create_admin(const std::string& user_name) {
        return User(user_name, true);
    }

    static bool valid_name(const std::string& user_name) {
        return !user_name.empty();
    }
};

class Report {
public:
    explicit Report(int value) : value_(value) {}

    int value() const { return value_; }
    int cached_value() const {
        std::lock_guard<std::mutex> guard(cache_mutex_);
        if (!cache_ready_) {
            cached_value_ = value_ * value_;
            cache_ready_ = true;
        }
        return cached_value_;
    }

private:
    int value_;
    mutable int cached_value_ = 0;
    mutable bool cache_ready_ = false;
    mutable std::mutex cache_mutex_;
};

int main() {
    std::cout << "Counter before objects: " << Counter::count() << '\n';
    {
        Counter first;
        Counter second;
        std::cout << "Counter with two objects: " << Counter::count() << '\n';
    }
    std::cout << "Counter after objects: " << Counter::count() << '\n';
    std::cout << "Maximum retries: " << Config::max_retries << '\n';

    const User admin = User::create_admin("Ada");
    std::cout << "Admin: " << admin.name << ", " << std::boolalpha << admin.is_admin << '\n';
    std::cout << "Valid name: " << User::valid_name(admin.name) << '\n';

    const Report report(7);
    std::cout << "Report value: " << report.value() << '\n';
    std::cout << "Cached square: " << report.cached_value() << '\n';
}
