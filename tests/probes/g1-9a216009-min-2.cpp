#include <cstdio>
struct Maker { int base; int make(int i) { return i + base; } };
template <class R, class C> R method(C &c, R (C::*pm)(int), int x) { return (c.*pm)(x); }
int main() {
    Maker m = { 100 };
    std::printf("%d\n", method(m, &Maker::make, 2));
    return 0;
}
