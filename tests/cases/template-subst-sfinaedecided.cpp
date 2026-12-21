// SFINAE trials decided on the read's signature under -templates=subst (cx-m86k): a value over the parameters
// (`enable_if<sizeof(T) <= 2>`), its failure dropping the candidate and its success declared from the substituted
// signature; and a `decltype(t.x)` return, a data member's declared type. Each chosen body is made, not replayed.
extern "C" int printf(const char *, ...);

template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
struct P { int x; double y; };
struct Q { char x; };

template <class T> typename enable_if<sizeof(T) <= 2, int>::type size(T) { return 1; }
template <class T> typename enable_if<!(sizeof(T) <= 2), int>::type size(T) { return 2; }
template <class T> auto first(const T &t) -> decltype(t.x) { return t.x + 1; }
template <class T> auto second(T *t) -> decltype(t->y) { return t->y * 2; }

int main() {
    P p = { 3, 1.25 };
    Q q = { 'a' };
    printf("%d %d %d %d\n", size('c'), size(1.5), size(p), size(q));
    printf("%d %d %.2f\n", first(p), first(q), second(&p));
    return 0;
}
