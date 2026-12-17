#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Student {
public:
    Student() = default;
    Student(std::string n, int m) : name(std::move(n)), marks(m) {}

    Student(const Student&) = default;
    Student& operator=(const Student&) = default;
    Student(Student&&) noexcept = default;
    Student& operator=(Student&&) noexcept = default;

    Student& set_marks(int m) {
        this->marks = m;
        return *this;
    }

    void print() const {
        std::cout << name << " scored " << marks << '\n';
    }

private:
    std::string name{"Unnamed"};
    int marks{0};
};

class NonCopyable {
public:
    NonCopyable() = default;
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
};

class MustInitialize {
public:
    explicit MustInitialize(const int& value) : constant(value), reference(value) {}

    void print() const {
        std::cout << "const/reference initialized: " << constant << '/' << reference << '\n';
    }

private:
    const int constant;
    const int& reference;
};

class ExplicitCount {
public:
    explicit ExplicitCount(int value) : value(value) {}
    int get() const { return value; }

private:
    int value;
};

class RawBuffer {
public:
    explicit RawBuffer(std::size_t size) : size(size), data(new int[size]{}) {}

    RawBuffer(const RawBuffer& other) : size(other.size), data(new int[other.size]) {
        for (std::size_t i = 0; i < size; ++i) {
            data[i] = other.data[i];
        }
    }

    RawBuffer& operator=(const RawBuffer& other) {
        if (this != &other) {
            int* replacement = new int[other.size];
            for (std::size_t i = 0; i < other.size; ++i) {
                replacement[i] = other.data[i];
            }
            delete[] data;
            data = replacement;
            size = other.size;
        }
        return *this;
    }

    RawBuffer(RawBuffer&& other) noexcept : size(other.size), data(std::exchange(other.data, nullptr)) {
        other.size = 0;
    }

    RawBuffer& operator=(RawBuffer&& other) noexcept {
        if (this != &other) {
            delete[] data;
            size = other.size;
            data = std::exchange(other.data, nullptr);
            other.size = 0;
        }
        return *this;
    }

    ~RawBuffer() {
        delete[] data;
    }

    int& at(std::size_t index) { return data[index]; }
    int at(std::size_t index) const { return data[index]; }
    std::size_t length() const { return size; }

private:
    std::size_t size;
    int* data;
};

class ScopedResource {
public:
    explicit ScopedResource(std::string label) : label(std::move(label)) {
        std::cout << "acquire " << this->label << '\n';
    }
    ~ScopedResource() { std::cout << "release " << label << '\n'; }
    ScopedResource(const ScopedResource&) = delete;
    ScopedResource& operator=(const ScopedResource&) = delete;

private:
    std::string label;
};

void print_count(ExplicitCount count) {
    std::cout << "explicit value: " << count.get() << '\n';
}

int main() {
    std::cout << "-- constructors and this --\n";
    Student default_student;
    default_student.print();
    Student student("Mira", 90);
    student.set_marks(95).print();
    const int source = 7;
    MustInitialize initialized(source);
    initialized.print();
    print_count(ExplicitCount{3});

    std::cout << "-- copy and move --\n";
    RawBuffer original(2);
    original.at(0) = 42;
    RawBuffer copied = original;
    copied.at(0) = 9;
    std::cout << "deep copy values: " << original.at(0) << '/' << copied.at(0) << '\n';
    RawBuffer moved = std::move(original);
    std::cout << "move sizes: " << original.length() << '/' << moved.length() << '\n';

    std::cout << "-- rule of zero --\n";
    std::vector<std::string> names{"Ada", "Lin"};
    auto names_copy = names;
    names_copy.push_back("Grace");
    std::cout << "vector sizes: " << names.size() << '/' << names_copy.size() << '\n';

    std::cout << "-- deterministic cleanup --\n";
    {
        ScopedResource file("report.txt");
        std::cout << "use report.txt\n";
    }
    std::cout << "scope ended\n";
}
