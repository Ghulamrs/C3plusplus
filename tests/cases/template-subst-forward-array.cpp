#include <cstdio>
#include <memory>
#include <string>
#include <utility>

template <class T, class... A> static std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }

struct Name {
    std::string s;
    explicit Name(const char *p) : s(p) {}
};

int main() {
    std::unique_ptr<Name> n = make_owned<Name>("abcdef");
    std::printf("%d\n", static_cast<int>(n->s.size()));
    return 0;
}
