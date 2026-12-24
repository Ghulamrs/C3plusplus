// cx-m87aa: a trial's `decltype` over the built-in operators that take integers alone - `%`, `&`, `|`, `^` ([expr.mul]/2,
// [expr.bit.and]: the usual arithmetic conversions' type), `<<`, `>>` and `~` ([expr.shift]/1, [expr.unary.op]/10: the promoted
// left operand's) - typed from the signature's read. Over a floating operand or a pointer none is built in: the trial fails
// quietly and the candidate beside it answers. Measured against clang -std=c++11 -pedantic-errors. One call per argument.
extern "C" int printf(const char *, ...);

template <class T> decltype(T() % 2) rem(T, int) { return 1; }
template <class T> int rem(T, long) { return 2; }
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
template <class T> decltype(~T()) inv(T, int) { return 13; }
template <class T> int inv(T, long) { return 14; }

// The type each makes, by its size and its sign.
template <class T> int bytes(T) { return (int)sizeof(T); }
template <class T> int below(T v) { return v - 8 < 0; }
template <class T> decltype(T() % 2) remOf(T t) { return t; }
template <class T> decltype(T() | 1LL) borOf(T t) { return t; }
template <class T> decltype(T() << 1LL) shlOf(T t) { return t; }
template <class T> decltype(1 >> T()) shrOf(T t) { return (int)t; }
template <class T> decltype(~T()) invOf(T t) { return t; }

int main() {
    int i = 5; double d = 2.5; char c = 'c'; unsigned u = 7; bool b = true; long long w = 3; int *p = &i;
    printf("%d %d %d %d %d\n", rem(i, 0), rem(d, 0), rem(c, 0), rem(u, 0), rem(p, 0));
    printf("%d %d %d %d\n", band(i, 0), band(d, 0), band(b, 0), band(p, 0));
    printf("%d %d %d %d\n", bor(w, 0), bor(d, 0), bor(c, 0), bor(p, 0));
    printf("%d %d %d\n", bxor(i, 0), bxor(d, 0), bxor(p, 0));
    printf("%d %d %d %d\n", shl(c, 0), shl(d, 0), shl(u, 0), shl(p, 0));
    printf("%d %d %d\n", shr(i, 0), shr(d, 0), shr(p, 0));
    printf("%d %d %d %d\n", inv(b, 0), inv(d, 0), inv(w, 0), inv(p, 0));
    printf("%d %d %d %d\n", bytes(remOf(c)), bytes(remOf(w)), below(remOf(u)), below(remOf(i)));
    printf("%d %d %d %d\n", bytes(borOf(c)), bytes(shlOf(c)), bytes(shlOf(w)), bytes(shrOf(w)));
    printf("%d %d %d %d\n", bytes(invOf(c)), bytes(invOf(w)), below(invOf(u)), below(invOf(b)));
    return 0;
}
