// R5 step 4: constructor templates whose trial forms, declared from the substituted signature, bodies owed until chosen.
#include <cstdio>

struct A { typedef int kind; int n; };

struct Box {
    int v;
    template <class T> Box(T t) : v(static_cast<int>(sizeof(T)) + 1) { (void)t; }
    template <class T> Box(T t, typename T::kind m) : v(t.n + m) {}
    Box(int x) : v(x) {}
    Box(int x, int y) : v(x * y) {}
};

template <class T> struct Holder {
    T value;
    template <class U> Holder(const U &u) : value(static_cast<T>(u.n + 3)) {}
};

int main() {
    A a;
    a.n = 4;
    double k = 21.5;
    Box b1(a);
    Box b2(k);
    Box b3(7);
    Box b4(a, 5);
    Box b5(3, 4);
    Holder<int> h(a);
    std::printf("%d %d %d %d %d %d\n", b1.v, b2.v, b3.v, b4.v, b5.v, h.value);
    return 0;
}
