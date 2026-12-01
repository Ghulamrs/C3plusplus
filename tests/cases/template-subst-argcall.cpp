// R5-c step 14: a dependent-name member call whose argument is itself a dependent call, chosen before the call that
// takes it - a function by a dependent name returning int or const int, a member returning T, and one returning T &.
#include <stdio.h>

int twice(int x) { return 2 * x; }
const int thrice(int x) { return 3 * x; }

template <typename T>
struct Box {
    T v;
    Box(T x);
    T half(T t) { return t / 2; }
    T &cell(T t) { v += t; return v; }
    int put(T t, int r) { return t + r; }
    int a(T t) { return put(t, twice(t)); }
    int b(T t) { return put(t, thrice(t)); }
    int c(T t) { return put(t, half(t)); }
    int d(T t) { return put(t, cell(t)); }
};

template <typename T>
Box<T>::Box(T x) : v(x) {}

int main() {
    Box<int> i(4);
    Box<short> s(6);
    const int ia = i.a(5), ib = i.b(5), ic = i.c(8), id = i.d(1);
    printf("%d %d %d %d %d\n", ia, ib, ic, id, i.v);
    const int sa = s.a(1), sb = s.b(2), sc = s.c(10), sd = s.d(4);
    printf("%d %d %d %d %d\n", sa, sb, sc, sd, s.v);
    return 0;
}
