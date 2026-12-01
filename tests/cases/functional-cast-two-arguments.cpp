// [stmt.ambig]/1: `T(a, b);` is an expression statement - a parenthesised declarator holds one
// declarator and never a comma, so no declaration reads it: a temporary of T is built from a and b.
// The .expected is g++'s output and the standard's answer. Beside it, `T (p), q;` still declares two.
extern "C" int printf(const char *, ...);

struct Iter {
    int *at;
    Iter(int *d, int j);
};
int made = 0;
Iter::Iter(int *d, int j) : at(d + j) { made++; *at += 10; }

namespace ns {
struct Pair {
    int s;
    Pair(int a, int b);
};
Pair::Pair(int a, int b) : s(a + b) { printf("pair %d\n", s); }
}

template <class T> struct Two {
    Two(T a, T b);
};
template <class T> Two<T>::Two(T a, T b) { printf("two %d\n", (int)(a * b)); }

struct Val {
    int v;
    Val();
};
Val::Val() : v(1) {}

typedef Iter iterator;

int main() {
    int data[3] = {1, 2, 3};
    int j = 1;
    iterator(data, j);
    printf("%d %d %d made %d\n", data[0], data[1], data[2], made);
    ns::Pair(3, 4);
    Two<int>(5, 6);
    for (Iter(data, 2); j < 3; j++) printf("j %d\n", j);
    printf("%d made %d\n", data[2], made);
    Val (p), q;
    printf("%d %d\n", p.v, q.v);
    return 0;
}
