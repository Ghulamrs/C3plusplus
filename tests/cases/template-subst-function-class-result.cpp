#include <cstdio>
#include <functional>
#include <string>

struct Id {
    int v;
    int w;
};

int main() {
    int base = 3;
    std::function<Id(int)> make = [base](int i) { return Id{i * base, i + base}; };
    std::function<std::string(int)> name = [base](int i) { return std::string(static_cast<std::size_t>(i + base), 'x'); };
    std::function<Id()> fixed = [base]() { return Id{base, base * 2}; };
    std::function<std::string()> word = [base]() { return std::string(static_cast<std::size_t>(base), 'y'); };
    const Id id = make(4);
    const std::string s = name(2);
    std::printf("%d %d %zu %d %zu\n", id.v, id.w, s.size(), fixed().w, word().size());
}
