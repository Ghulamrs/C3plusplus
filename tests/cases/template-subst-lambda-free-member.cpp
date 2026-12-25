// A lambda with no capture in a member body: held by its type and called, made a pointer to function
// (its conversion's `__invoke`), over the class's parameter and beside a capturing one.
extern "C" int printf(const char *, ...);

int apply(int (*f)(int), int v) { return f(v) + 1; }

template <class T> struct Holder {
    T v;
    int called(int n) const { auto by = [](T a, int b) { return static_cast<int>(a) * b; }; return by(v, n); }
    int held(int n) {
        auto twice = [](int a) { return a * 2 + static_cast<int>(sizeof(char)); };
        return twice(n) + twice(static_cast<int>(v));
    }
    int beside(int n) {
        auto plain = [](T a) -> T { return a + 1; };
        auto adds = [n](T a) { return static_cast<int>(a) + n; };
        return adds(plain(v));
    }
    int pointer(int n) {
        int (*f)(int) = [](int a) { return a - static_cast<int>(T(2)); };
        int (*g)(int) = [](int a) { return a * 5; };
        int one = apply(f, n), two = apply(g, n);
        return one + two;
    }
};

int main() {
    Holder<int> a = { 4 };
    Holder<double> b = { 2.5 };
    printf("%d %d %d %d\n", a.called(3), a.held(5), a.beside(6), a.pointer(7));
    printf("%d %d %d %d\n", b.called(3), b.held(5), b.beside(6), b.pointer(7));
    return 0;
}
