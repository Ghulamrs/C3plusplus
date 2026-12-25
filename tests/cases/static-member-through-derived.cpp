// [class.qual]/1: `D::g` is looked up in D and then in its bases - a static member function a base declares, called, taken as a
// value, through a second base, a class template's specialization and a template's own parameter.
#include <cstdio>

struct Base {
    static int g() { return 5; }
    static int scale(int a) { return a * 2; }
    static int scale(int a, int b) { return a * b; }
};
struct Pad { static int width() { return 80; } };
struct Mid : Base, Pad {};
struct Leaf : Mid { static int g() { return 9; } };
struct Hidden : private Base {
    static int ask() { return Hidden::g() + 1; }
};

template <class T> struct Traits : T {
    int own() const { return T::g() + Traits::scale(3); }
};

template <class T> int call() { return T::g(); }
template <class T> int both(int k) {
    T::g();
    return T::scale(k) + T::scale(k, k) + T::width();
}
static int apply(int (*f)(), int n) { return f() + n; }

int main() {
    std::printf("%d %d %d\n", Mid::g(), Leaf::g(), Mid::scale(4));
    std::printf("%d %d\n", Mid::scale(4, 5), Leaf::width());
    std::printf("%d %d\n", call<Mid>(), call<Leaf>());
    std::printf("%d %d\n", both<Mid>(3), both<Leaf>(4));
    std::printf("%d %d\n", Traits<Mid>().own(), Traits<Leaf>::scale(6));
    std::printf("%d %d\n", apply(Mid::g, 1), apply(&Leaf::width, 2));
    std::printf("%d\n", Hidden::ask());
    return 0;
}
