#include <cstdio>

struct S {
    int a = 1;
    int b = 2;
};

int main() {
    S s{};
    S t;
    S u = S();
    std::printf("%d %d %d %d %d %d\n", s.a, s.b, t.a, t.b, u.a, u.b);
}
