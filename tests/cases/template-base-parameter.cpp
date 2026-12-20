#include <cstdio>

struct A { int a() const { return 7; } };
template <class B> struct TD : B { int b() const { return this->a() + 1; } };

int main() {
    TD<A> t;
    std::printf("%d\n", t.b());
}
