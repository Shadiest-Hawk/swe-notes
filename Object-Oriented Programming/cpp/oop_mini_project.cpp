#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class AuditLogger {
public:
    void record(const std::string& message) const { std::cout << "audit: " << message << '\n'; }
};

class Authenticatable {
public:
    virtual ~Authenticatable() = default;
    virtual bool authenticate(const std::string& token) const = 0;
};

class Notifier {
public:
    virtual ~Notifier() = default;
    virtual void notify(const std::string& message) const = 0;
};

class User : public Authenticatable {
    static int next_id_;
    static int active_users_;
    const int id_;
    std::string name_;
    std::string token_;
protected:
    const AuditLogger& logger_;
    User(std::string name, std::string token, const AuditLogger& logger)
        : id_(next_id_++), logger_(logger) {
        set_name(std::move(name));
        if (token.empty()) throw std::invalid_argument("token cannot be empty");
        token_ = std::move(token);
        ++active_users_;
        logger_.record("created user " + std::to_string(id_));
    }
    void set_name(std::string name) {
        if (name.empty()) throw std::invalid_argument("name cannot be empty");
        name_ = std::move(name);
    }
public:
    virtual ~User() { --active_users_; }
    User(const User&) = delete;
    User& operator=(const User&) = delete;
    int id() const { return id_; }
    const std::string& name() const { return name_; }
    bool authenticate(const std::string& token) const override { return token == token_; }
    virtual bool can_access(const std::string& course) const = 0;
    virtual void notify(const std::string& message) const = 0;
    static int active_users() { return active_users_; }
};
int User::next_id_ = 1;
int User::active_users_ = 0;

class Member final : public User, public Notifier {
public:
    Member(std::string name, std::string token, const AuditLogger& logger)
        : User(std::move(name), std::move(token), logger) {}
    bool can_access(const std::string& course) const override { return course == "C++"; }
    void notify(const std::string& message) const override { std::cout << "member " << name() << ": " << message << '\n'; }
};

class Admin final : public User, public Notifier {
public:
    Admin(std::string name, std::string token, const AuditLogger& logger)
        : User(std::move(name), std::move(token), logger) {}
    bool can_access(const std::string&) const override { return true; }
    void notify(const std::string& message) const override { std::cout << "admin " << name() << ": " << message << '\n'; }
};

class SystemRegistry {
    std::vector<std::unique_ptr<User>> users_;
    const AuditLogger& logger_; // Aggregation: logger is shared and owned elsewhere.
public:
    explicit SystemRegistry(const AuditLogger& logger) : logger_(logger) {}
    void add(std::unique_ptr<User> user) {
        logger_.record("registered user " + std::to_string(user->id()));
        users_.push_back(std::move(user)); // Composition: registry owns users.
    }
    void show_access(const std::string& course) const {
        for (const auto& user : users_)
            std::cout << user->name() << " access to " << course << ": "
                      << (user->can_access(course) ? "granted" : "denied") << '\n';
    }
    void notify_all(const std::string& message) const {
        for (const auto& user : users_) user->notify(message); // Runtime polymorphism.
    }
    bool authenticate(int id, const std::string& token) const {
        for (const auto& user : users_) if (user->id() == id) return user->authenticate(token);
        return false;
    }
};

// Intended output is shown in section 1 of the companion notes.
int main() {
    AuditLogger logger;
    {
        SystemRegistry registry(logger);
        auto member = std::make_unique<Member>("Asha", "m-secret", logger);
        auto admin = std::make_unique<Admin>("Ravi", "a-secret", logger);
        const int member_id = member->id();
        registry.add(std::move(member));
        registry.add(std::move(admin));
        std::cout << "active users: " << User::active_users() << '\n';
        std::cout << "Asha authenticated: " << (registry.authenticate(member_id, "m-secret") ? "yes" : "no") << '\n';
        registry.show_access("C++");
        registry.notify_all("Course access updated");
    }
    std::cout << "active users after registry: " << User::active_users() << '\n';
}
