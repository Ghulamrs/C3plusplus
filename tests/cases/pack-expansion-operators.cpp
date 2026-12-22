// A value pack under the operators an expansion's pattern may hold, each a constant the read could fold from the
// pack's stand-in and must not: `!`, a conditional, a cast that narrows, a subscript, `==`.
extern "C" int printf(const char *, ...);

int add(int a, int b) { return a + b; }
static const int tab[4] = { 10, 20, 30, 40 };

template <int... Ns> int notted() { return add((!Ns)...); }
template <int... Ns> int less() { int a[] = { (5 < Ns ? 1 : 0)... }; return a[0] * 10 + a[1]; }
template <int... Ns> int lessCall() { return add((5 < Ns ? 1 : 0)...); }
template <int... Ns> int narrowed() { return add(static_cast<unsigned char>(Ns)...); }
template <int... Ns> int indexed() { return add(tab[Ns]...); }
template <int... Ns> int same() { int a[] = { (Ns == 7)... }; return a[0] * 10 + a[1]; }

int main() {
    printf("%d %d %d\n", notted<5, 7>(), notted<0, 7>(), notted<0, 0>());
    printf("%d %d %d\n", less<9, 9>(), less<9, 1>(), lessCall<6, 5>());
    printf("%d %d\n", narrowed<300, 513>(), narrowed<-1, 256>());
    printf("%d %d\n", indexed<3, 2>(), indexed<0, 0>());
    printf("%d %d %d\n", same<7, 7>(), same<1, 7>(), same<0, 1>());
    return 0;
}
