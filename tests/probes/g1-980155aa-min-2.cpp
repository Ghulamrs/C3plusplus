#include <cstdio>
struct Odd {
    int v;
    Odd &operator=(const Odd &o) { v = o.v; return *this; }
    Odd &operator=(Odd &o) { v = o.v + 10; return *this; }
};
int main() {
    Odd a, b;
    b.v = 1;
    a = b;
    std::printf("%d\n", a.v);
    return 0;
}
