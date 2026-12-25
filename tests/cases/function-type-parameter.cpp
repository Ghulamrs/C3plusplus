// [dcl.fct]/5: a parameter written with a function's type is a pointer to that function - in a function, a member
// function, a function template and a class template's member; declared one way and defined the other, it is one function.
#include <cstdio>

template <class T>
struct Q {
    int w;
    Q() : w(3) {}
    int through(int f(int)) const { return f(w); }
};

int apply(int f(int), int v) { return f(v); }

int both(int f(int), int g(int), int v);
int both(int (*f)(int), int (*g)(int), int v) { return f(g(v)); }

template <class X>
int fn(Q<X> &q, int f(int)) {
    return f(q.w);
}

template <class X>
X map(X x, X f(X)) {
    return f(x);
}

struct Table {
    int run(int f(int, int), int a, int b) const { return f(a, b); }
};

int inc(int k) { return k + 1; }
int add(int a, int b) { return a + b; }
double half(double d) { return d / 2; }

int main() {
    Q<int> q;
    Table t;
    std::printf("%d %d %d\n", apply(inc, 1), both(inc, inc, 5), t.run(add, 2, 3));
    std::printf("%d %d %d %g\n", fn(q, inc), q.through(inc), map(4, inc), map(3.0, half));
    return 0;
}
