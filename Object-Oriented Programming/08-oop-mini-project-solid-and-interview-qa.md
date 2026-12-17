# 08. OOP Mini Project, SOLID Principles & Master Interview Q&A
> Based on [OOPS COMPLETE NOTES - Shivansh Vasu.pdf](./Resources/OOPS%20COMPLETE%20NOTES%20-%20Shivansh%20Vasu.pdf) · Code: [cpp/oop_mini_project.cpp](./cpp/oop_mini_project.cpp) | [python/oop_mini_project.py](./python/oop_mini_project.py)
> **Interview TL;DR:** OOP organizes state and behavior around objects; encapsulation protects invariants, abstraction exposes useful contracts, inheritance models genuine “is-a” relationships, and polymorphism lets callers use a common contract while implementations vary. Prefer composition for assembled behavior, use ownership deliberately, and apply SOLID to keep changes local and contracts dependable.

---

## 1. Real-world mini project: users, roles, courses, and access

The system has a shared `AuditLogger`, a `SystemRegistry` that owns its users, and role-specific `Member` and `Admin` objects. A member can access the C++ course; an admin can access every course. Both can authenticate and receive notifications through common interfaces.

### 1.1 Where the OOP concepts appear

| Concept | In this system | Why it helps |
|---|---|---|
| Encapsulation | `User` keeps its identity, name, and token private; construction validates name/token | Invalid state cannot be introduced through ordinary public operations |
| Abstraction | `Authenticatable` and `Notifier` define contracts; `User` also requires role access behavior | Callers depend on capabilities, not implementation details |
| Inheritance | `Member` and `Admin` extend the shared `User` identity and authentication behavior | Shared fundamentals are implemented once |
| Polymorphism | Registry iterates `unique_ptr<User>` and calls virtual role and notification methods | Each actual role supplies its behavior at runtime |
| Static state | `next_id_` generates IDs and `active_users_` tracks live instances | These values belong to the class, not one instance |
| Composition | Registry owns users through `unique_ptr` | Users are destroyed with their owning registry |
| Aggregation | Registry and users refer to a shared `AuditLogger` | The logger lives outside and can be shared |
| Constructors / const | Constructors establish valid objects; read operations are `const` | State starts valid and queries promise not to mutate it |
| Virtual destructor | `User` has a virtual destructor | Deleting a derived object through a base pointer cleans up the full object correctly |

### 1.2 Complete runnable C++ example and output

The complete source is [oop_mini_project.cpp](./cpp/oop_mini_project.cpp). This listing mirrors that file; compile with `g++ -std=c++20 -Wall -Wextra -Wpedantic`.

```cpp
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

// Intended output is shown below.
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
```

```text
audit: created user 1
audit: created user 2
audit: registered user 1
audit: registered user 2
active users: 2
Asha authenticated: yes
Asha access to C++: granted
Ravi access to C++: granted
member Asha: Course access updated
admin Ravi: Course access updated
active users after registry: 0
```

### 1.3 Reading the design

The base class owns shared identity and authentication; concrete roles answer the same `can_access` request differently. Registry code does not branch on role type. `unique_ptr` communicates sole ownership and makes the virtual destructor essential. The logger is a borrowed reference, so it must outlive registry and users. The example deletes copying of `User` to avoid accidentally duplicating identity or live-user accounting.

---

## 2. SOLID principles

SOLID is a set of design heuristics for keeping changes understandable. It does not mean “make a class for every noun”; use it when it reduces coupling or clarifies a contract.

| Principle | First-principles meaning | Bad intuition | Better intuition |
|---|---|---|---|
| **S — Single Responsibility** | A module should have one cohesive reason to change | One `UserManager` validates users, stores them, sends email, and writes audit files | Keep identity rules in `User`, persistence in a repository, and messaging behind a notifier |
| **O — Open/Closed** | New behavior should often be addable without rewriting stable callers | Add `if role == ...` branches throughout every registry operation | Add a role implementation behind `User`’s virtual contract |
| **L — Liskov Substitution** | A subtype must honor the promises callers rely on for the base type | A subtype overrides access to throw “unsupported” where callers expect a Boolean decision | Every `User` subtype safely answers access and authentication according to the documented contract |
| **I — Interface Segregation** | Clients should depend on small capabilities they actually use | Every class must implement a huge interface containing payment, notification, export, and access methods | Separate `Authenticatable`, `Notifier`, and access behavior so clients request only needed capability |
| **D — Dependency Inversion** | High-level policy should depend on abstractions; details plug in behind them | Registry directly constructs an SMTP client and hard-codes a database | Inject a logger/notifier/repository contract so policy can use alternate implementations |

A quick interview example: if adding `Guest` requires editing multiple `if/else` chains, polymorphic extension may help (O). If `Guest` cannot honor a promise of all `User`s, the base contract is wrong (L). SOLID principles work together, but none excuses an unclear domain model.

---

## 3. Master OOP interview Q&A

1. **What is OOP?** A way to organize programs as objects that combine state with operations and expose contracts to collaborators.
2. **What is a class versus an object?** A class defines a type and its rules; an object is one runtime instance with its own state.
3. **What is encapsulation?** Keeping representation and its rules together while restricting direct access so invariants stay true.
4. **What is abstraction?** Showing the operations a caller needs while hiding irrelevant implementation detail.
5. **Abstraction versus encapsulation?** Abstraction focuses on the useful contract; encapsulation protects how state is represented and changed.
6. **What is inheritance?** Defining a more specific type from a base type, reusing or refining its contract and implementation.
7. **When use composition over inheritance?** When one object can be built from collaborators or behavior can vary independently; inheritance is best for a genuine substitutable “is-a” relationship.
8. **What is polymorphism?** One common operation can produce behavior based on the actual object type; virtual dispatch is runtime polymorphism in C++.
9. **Overloading versus overriding?** Overloading uses the same name with different parameter signatures; overriding replaces a virtual base operation in a derived class.
10. **What is an abstract class?** A class that cannot be instantiated, commonly because it declares at least one pure virtual function; it may still contain state and implemented methods.
11. **C++ interface versus abstract class?** C++ has no separate `interface` keyword. An interface is a design role usually expressed as a class with pure virtual methods and a virtual destructor; an abstract class may also hold shared state and implementation.
12. **What are vtable and vptr?** Common implementation techniques: a compiler-generated virtual-function table stores dispatch targets, and a polymorphic object typically has a hidden pointer to the relevant table. The C++ standard specifies behavior, not these exact internals.
13. **Why a virtual destructor?** Deleting a derived instance through a base pointer must run derived cleanup and then base cleanup; a polymorphic ownership base should usually have a virtual destructor.
14. **What is object slicing?** Copying a derived object into a base object by value discards the derived portion. Use references or pointers for polymorphic use.
15. **Shallow versus deep copy?** A shallow copy duplicates member values such as pointers, possibly sharing the same allocation; a deep copy duplicates owned resources. Prefer value members or explicit ownership semantics.
16. **What is the diamond problem?** Multiple inheritance can create two base subobjects when two parents share a base. C++ virtual inheritance can make the shared base unique, though it adds complexity.
17. **What is `this`?** In a non-static C++ member function, `this` points to the object on which the function was called; it is absent from static member functions.
18. **What does `static` mean for a class member?** It belongs to the class rather than each instance. A static data member is shared; a static member function has no `this` pointer.
19. **Constructor versus destructor?** A constructor establishes a valid object; a destructor releases resources or performs required cleanup when its lifetime ends.
20. **What is RAII?** Resource Acquisition Is Initialization: tie a resource’s lifetime to an object’s lifetime so scope exit reliably releases it. `unique_ptr`, locks, and file wrappers use this pattern.
21. **RAII versus garbage collection?** RAII usually releases resources deterministically at scope/lifetime end; tracing GC finds unreachable objects later. Both manage memory, but external resources often still need explicit lifetime handling.
22. **What is a const member function?** It promises not to modify the object’s observable non-mutable state through `this`; it can be called on const objects.
23. **What is a static counter’s limitation?** It is process-wide shared state in a simple single-process program; thread safety, persistence, and distributed uniqueness require additional design.
24. **What is dependency inversion?** High-level policy refers to a stable abstraction, while concrete details implement or get injected behind that abstraction.
25. **How do you choose inheritance or composition?** Ask whether callers should be able to substitute the subtype anywhere the base is expected. If not, compose collaborators instead.
26. **Why prefer `unique_ptr<Base>` for owned polymorphic objects?** It represents exclusive ownership, cleans up automatically, and enables virtual dispatch through the base interface.
27. **What is the difference between aggregation and composition?** Both describe “has-a”; composition suggests strong lifetime ownership, while aggregation is a weaker reference to an independently owned object.
28. **Does encapsulation mean every field needs getters and setters?** No. Expose only operations that make sense; unrestricted setters can undermine the invariants encapsulation is meant to protect.
29. **What is coupling and cohesion?** Coupling is dependence between modules; cohesion is how closely a module’s responsibilities fit together. Good designs aim for purposeful, limited coupling and high cohesion.
30. **Can multiple inheritance be useful?** Yes, for small independent capabilities such as `Notifier`; avoid ambiguous or tangled stateful inheritance where composition gives a clearer model.

---

## 4. Master self-check

### Cover and recall

- [ ] Explain encapsulation, abstraction, inheritance, and polymorphism using the registry example.
- [ ] Trace ownership: who creates, owns, references, and destroys each object?
- [ ] Explain why `User` and interface destructors are virtual.
- [ ] Describe what changes when adding a new role without editing registry behavior.
- [ ] Explain all five SOLID principles with a concrete failure and improvement.
- [ ] Distinguish object slicing from shallow copying, and composition from inheritance.
- [ ] Explain what C++ guarantees versus what common vtable/vptr implementations do.
- [ ] Compare RAII with tracing garbage collection and state why resource lifetime matters.

### 60-second pre-interview cheat sheet

| Prompt | Short answer |
|---|---|
| Protect state? | Encapsulation + invariant-checking operations |
| Hide details? | Abstraction through a focused contract |
| Reuse shared behavior? | Inheritance only where substitution is valid; otherwise composition |
| Vary behavior by runtime type? | Virtual functions and polymorphism |
| Own one polymorphic object? | `std::unique_ptr<Base>` and virtual destructor |
| Class-wide data? | `static` member; account for shared-state limits |
| Resource cleanup? | RAII ties cleanup to object lifetime |
| Extend safely? | Small interfaces, stable contracts, injected dependencies |
| Evaluate design? | SOLID as heuristics; check invariants, ownership, and substitution |
