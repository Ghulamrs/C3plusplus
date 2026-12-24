// [conv.mem]/1, [expr.eq]/2, [conv.bool]: the literal 0 as the null pointer to a member function - compared,
// returned, an arm of `?:`, an initialiser - and such a pointer as a truth value; in a template's body as well.
extern "C" int printf(const char *, ...);

struct S {
    int m;
    int h() { return 1; }
    int g() { return 2; }
    int c() const { return 3; }
    virtual int v() { return 7; }
};
struct D : S { int v() { return 9; } };
typedef int (S::*F)();
typedef int (S::*C)() const;
typedef int S::*M;

F none() { return 0; }
F null() { return nullptr; }
F pick(int k) { return k == 1 ? &S::h : k == 2 ? &S::v : 0; }
F left(int k) { return k ? 0 : &S::g; }
C constant(int k) { return k ? &S::c : nullptr; }
M data(int k) { return k ? &S::m : 0; }

template <class P> struct Q {
    static P pick(int k, P p) { return k ? p : 0; }
    static P none() { return 0; }
    static bool is(P p) { return p == 0; }
    static bool no(P p) { return 0 != p; }
    static int truth(P p) { return p ? 1 : 0; }
};
template <class T, class P> bool empty(P p) { P q = 0; return p == 0 && !q; }

int calls = 0;
F counted() { ++calls; return &S::g; }

int main() {
    D d;
    d.m = 4;
    S &s = d;
    for (int i = 0; i < 3; ++i) {
        F f = pick(i);
        printf("%d %d %d %d\n", f == 0, f != 0, !f, f ? (s.*f)() : -1);
    }
    F zero = 0;
    F list[2] = { &S::h, 0 };
    printf("%d %d %d %d\n", zero == 0, list[0] == 0, list[1] == 0, zero != 0);
    printf("%d %d %d %d\n", none() == 0, null() != 0, left(1) == 0, (s.*left(0))());
    printf("%d %d %d %d\n", constant(0) == 0, (s.*constant(1))(), data(0) == 0, s.*data(1));
    bool both = none() || counted(), one = counted() && none();
    printf("%d %d %d\n", both, one, calls);
    printf("%d %d %d\n", Q<F>::is(Q<F>::none()), Q<F>::no(Q<F>::pick(1, &S::h)), Q<F>::no(Q<F>::pick(0, &S::h)));
    printf("%d %d %d\n", Q<F>::truth(&S::g), empty<S, F>(&S::h), empty<S, F>(0));
    printf("%d %d %d\n", Q<M>::is(Q<M>::none()), Q<M>::no(Q<M>::pick(1, &S::m)), Q<M>::truth(Q<M>::pick(0, &S::m)));
    return 0;
}
