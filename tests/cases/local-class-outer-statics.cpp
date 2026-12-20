#include <cstdio>
struct Outer {
    enum Kind { One = 1, Two = 2 };
    typedef int Count;
    static int twice(int v) { return v * 2; }
    static const int base = 10;
    int run() {
        struct Local {
            Count n;
            int get() { return n + Two + twice(One) + base; }
        };
        Local l = { 3 };
        return l.get();
    }
};
template <class T>
struct Held {
    static T scale(T v) { return v * 3; }
    enum { Step = 4 };
    T run(T v) {
        struct Local {
            T get(T w) { return scale(w) + Step; }
        };
        Local l;
        return l.get(v);
    }
};
int main() {
    Outer o;
    Held<int> h;
    std::printf("%d %d\n", o.run(), h.run(5));
}
