// SFINAE decltype trials decided on the read's signature under -templates=subst (cx-m86l): a parameter named and
// parenthesised, a literal, `sizeof`, `T()`, `T(x)`, a cast to a scalar and the built-in arithmetic, comparisons and
// logic over arithmetic operands - each return type formed from the substituted signature, each body made, not replayed.
extern "C" int printf(const char *, ...);

template <class T, class U> auto pick(T t, U u) -> decltype(u) { return t < 0 ? u : u + 1; }
template <class T> auto self(T &t) -> decltype((t)) { return t; }
template <class T> auto one(T) -> decltype(7) { return 7; }
template <class T> decltype(sizeof(T) + 1) bytes(T) { return sizeof(T) * 2; }
template <class T> decltype(T()) zero(T) { return T(); }
template <class T> decltype(T(1) * 3) thrice(T) { return T(1) * 3; }
template <class T, class U> auto sum(T t, U u) -> decltype(t + u) { return t + u; }
template <class T> auto neg(T t) -> decltype(-t) { return -t; }
template <class T> auto less(T t) -> decltype(t < 2 && t > -2) { return t < 2 && t > -2; }
template <class T> auto whole(T t) -> decltype(static_cast<long long>(t)) { return static_cast<long long>(t); }
template <class T> decltype((T *)0) none(T) { return 0; }

int main() {
    int i = 4;
    self(i) = 9;
    printf("%d %d %d %d\n", pick(1, 'b'), i, one(2.5), static_cast<int>(bytes('c')));
    printf("%d %.1f %d %.2f\n", zero(5), thrice(1.5), static_cast<int>(sizeof(thrice('a'))), sum(2, 0.25));
    printf("%d %d %d %d\n", neg(static_cast<short>(3)), static_cast<int>(sizeof(neg('x'))), less(1), less(3));
    printf("%d %d %d\n", static_cast<int>(whole(7.9)), static_cast<int>(sizeof(whole(1))), none(i) == 0);
    return 0;
}
