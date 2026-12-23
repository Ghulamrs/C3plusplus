// [dcl.fct]: a member function that returns a pointer to member function or to function, its own const within the parentheses.
extern "C" int printf(const char *, ...);
struct S {
    int a;
    int f() const { return a; }
    int g() const { return a + 1; }
    int h(int x) { return a * x; }
    int (S::*pm() const)() const { return &S::f; }
    int (S::*pn(int k) const)(int);
    static int (S::*ps())() const;
    static int (S::*pt())() const { return &S::f; }
    int (*fp())(int);
    static int twice(int x) { return x * 2; }
};
int (S::*S::pn(int k) const)(int) { if (k) return &S::h; return 0; }
int (S::*S::ps())() const { return &S::g; }
int (*S::fp())(int) { if (a) return &S::twice; return 0; }
int main() {
    S s = { 7 };
    const S &c = s;
    printf("%d %d %d %d\n", (c.*c.pm())(), (s.*c.pn(1))(6), (s.*S::ps())(), c.pn(0) == 0 && S::pt() != 0);
    printf("%d\n", s.fp()(5));
    return 0;
}
