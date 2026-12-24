// Open: a trial whose `decltype` holds `&`, `|`, `^`, `<<` or `>>` over a floating operand or a pointer has no built-in operator
// ([expr.bit.and], [expr.shift]/1) and fails quietly; the replay forms it (band(d, 0) answers 3) - found by cx-m87aa, 2026-12-24.
extern "C" int printf(const char *, ...);
template <class T> decltype(T() & 1) band(T, int) { return 3; }
template <class T> int band(T, long) { return 4; }
template <class T> decltype(T() | T()) bor(T, int) { return 5; }
template <class T> int bor(T, long) { return 6; }
template <class T> decltype(1 ^ T()) bxor(T, int) { return 7; }
template <class T> int bxor(T, long) { return 8; }
template <class T> decltype(T() << 1) shl(T, int) { return 9; }
template <class T> int shl(T, long) { return 10; }
template <class T> decltype(1 >> T()) shr(T, int) { return 11; }
template <class T> int shr(T, long) { return 12; }
int main() {
    int i = 5; double d = 2.5; char c = 'c'; bool b = true; int *p = &i;
    printf("%d %d %d %d\n", band(i, 0), band(d, 0), band(b, 0), band(p, 0));
    printf("%d %d %d %d\n", bor(i, 0), bor(d, 0), bor(c, 0), bor(p, 0));
    printf("%d %d %d\n", bxor(i, 0), bxor(d, 0), bxor(p, 0));
    printf("%d %d %d %d\n", shl(c, 0), shl(d, 0), shl(i, 0), shl(p, 0));
    printf("%d %d %d\n", shr(i, 0), shr(d, 0), shr(p, 0));
    return 0;
}
