#include <cstdio>

struct S {
    int a = 1;
    int b = 2;
};

int main() {
    S s = {5};
    S t{6, 7};
    std::printf("%d %d %d %d\n", s.a, s.b, t.a, t.b);
}
