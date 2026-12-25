// [dcl.fct]: a member function that returns a pointer to member function or to function, its own const within the parentheses.
extern "C" int printf(const char *, ...);
struct S {
    int a;
    int f() const { return a; }
    int g() const { return a + 1; }
    int h(int x) { return a * x; }
    int i(int x) { return a - x; }
    int (S::*pm() const)() const { return &S::f; }
    int (S::*pn(int k) const)(int);
    static int (S::*ps())() const;
    static int (S::*pt())() const { return &S::f; }
    int (*fp())(int);
    int (S::*none(int k) const)(int);
    int (*maybe())(int);
    static int twice(int x) { return x * 2; }
};
int (S::*S::pn(int k) const)(int) { if (k) return &S::h; return &S::i; }
int (S::*S::ps())() const { return &S::g; }
int (*S::fp())(int) { return &S::twice; }
int (S::*S::none(int k) const)(int) { if (k) return &S::h; return 0; }
int (*S::maybe())(int) { if (a) return &S::twice; return 0; }
typedef int (S::*Get)() const;
Get byTypedef() { return &S::f; }
Get const byConst() { return &S::g; }
int through(Get (*from)(), const S &s) { return (s.*from())(); }
int main() {
    S s = { 7 };
    const S &c = s;
    printf("%d %d %d %d\n", (c.*c.pm())(), (s.*c.pn(1))(6), (s.*c.pn(0))(6), (s.*S::ps())());
    printf("%d %d\n", (c.*S::pt())(), s.fp()(5));
    printf("%d %d\n", through(&byTypedef, s), (s.*byConst())());
    printf("%d %d %d\n", (s.*c.none(1))(6), c.none(0) == 0 && S::pt() != 0, s.maybe()(5));
    return 0;
}
