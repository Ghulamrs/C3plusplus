#include <cstdio>
struct Outer {
    int base;
    template <class T> operator T() const { return static_cast<T>(base) + static_cast<T>(0.5); }
};
int main() {
    Outer o = { 7 };
    double asD = o;
    int asI = o;
    std::printf("%.1f %d\n", asD, asI);
    return 0;
}
