// Four statements that open with a type's name or are one: `T f();` declares a function in a block ([dcl.init]/10), `void()` is
// a value of no type ([expr.type.conv]/2), and `T : ;` is a label, whose names are apart from every other ([basic.funscope]).
#include <cstdio>

struct T {
    int v;
    T() : v(1) { std::printf("built\n"); }
    T(int k) : v(k) { std::printf("built %d\n", k); }
};
typedef int I;
T f() { return T(9); }
int calls = 0;
void count() { calls++; }
void nothing(int k) { return k > 0 ? count() : void(); }
template <class R> R zero() { return R(); }
template <class R> void drop(int k) { R(); k > 1 ? R() : void(); }

int local() {
    T f();
    T g(), *p = 0;
    int h();
    return p == 0 ? f().v : 0;
}
int labels(int k) {
    int n = 0;
T:
    n++;
    if (n < k) goto T;
    goto I;
    n = 100;
I:;
    { T t(n); n += t.v; }
    return n;
}

int main() {
    void();
    void(), calls++;
    calls > 5 ? void() : count();
    nothing(1);
    nothing(0);
    zero<void>();
    drop<void>(1);
    drop<void>(2);
    std::printf("%d %d %d\n", calls, local(), labels(3));
    return zero<int>();
}
