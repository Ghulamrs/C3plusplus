#include <cstdio>

struct Adder {
    int by;
    int operator()(int i) const { return i + by; }
};

template <class F> struct Model {
    static void *clone(void *p) { return new F(*static_cast<F *>(p)); }
    static int call(void *p, int i) { return (*static_cast<F *>(p))(i); }
    static void destroy(void *p) { delete static_cast<F *>(p); }
};

int main() {
    Adder a = { 5 };
    void *first = &a;
    void *copy = Model<Adder>::clone(first);
    a.by = 7;
    std::printf("%d %d\n", Model<Adder>::call(copy, 10), Model<Adder>::call(first, 10));
    Model<Adder>::destroy(copy);
}
