#include <cstdio>
#include <vector>
template <class E> struct Outer {
    struct Inner {
        std::vector<int> v;
        int run(int p) { int s = 0; auto f = [&](int x) { s += x; return s + (int)v.size(); }; return f(p) + f(p); }
    };
    Inner in; E e;
    int go(int p) { auto f = [&](int x) { return in.run(x) + (int)sizeof(e); }; return f(p); }
    int twoSame(int p) {
        int acc = 0;
        for (int i = 0; i < 3; i++) { auto f = [&](int x) { acc += x * i; }; f(p); }
        { auto f = [&](int x) { acc += x; }; f(p); }
        return acc;
    }
};
template <class A, class B> struct Two {
    A a; B b;
    int mix() { auto f = [&]() { return (int)sizeof(a) * 10 + (int)sizeof(b); }; return f(); }
};
int main() {
    Outer<char> o; o.in.v.assign(2, 0); Outer<double> p; p.in.v.assign(5, 0);
    Two<char, int> t; Two<int, char> u; Two<char, int> t2;
    std::printf("%d %d %d %d %d %d %d\n", o.go(3), p.go(4), o.twoSame(2), p.twoSame(3), t.mix(), u.mix(), t2.mix());
    return 0;
}
