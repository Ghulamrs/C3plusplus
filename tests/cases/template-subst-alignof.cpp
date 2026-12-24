// cx-m87am: `alignof(T)` in a template's body is the binding's, as `sizeof(T)` is: a value, a const local, an enumerator, a label.
extern "C" int printf(const char *, ...);
struct Six { short a[3]; };
template <class T> int plain(T) { return static_cast<int>(alignof(T) * 100 + sizeof(T) * 10 + alignof(T &)); }
template <class T> int row(T) { return static_cast<int>(alignof(T[3])); }
template <class T> int local(T) { enum { E = alignof(T) }; const int k = E; static int s = k + 1; return s * 10 + E; }
template <class T> int label(T, int i) { switch (i) { case alignof(T): return 1; case alignof(T) + 1: return 2; } return 3; }
template <class T> int asserted(T) { static_assert(alignof(T) <= sizeof(T), "aligned"); const int k = alignof(T); return k; }
template <class T> struct M { int h() { return static_cast<int>(alignof(T)) + 1; } };
int main() {
    Six s = { { 1, 2, 3 } };
    printf("%d %d %d\n", plain('a'), plain(1), plain(s));
    printf("%d %d %d\n", row('a'), row(1.5f), row(s));
    printf("%d %d %d\n", local('a'), local(1), local(s));
    printf("%d %d %d\n", label('a', 1), label(1, 5), label(s, 1));
    M<short> m; M<Six> n;
    printf("%d %d %d %d\n", asserted(1), asserted(s), m.h(), n.h());
    return 0;
}
