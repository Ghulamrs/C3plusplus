// cx-m87al: `(void)t`, t a local or a parameter of a class: a discarded lvalue ([expr.static.cast]/6) - nothing is read,
// copied or converted, so the class's conversion function is never called.
extern "C" int printf(const char *, ...);

struct Quiet {
    int n;
    operator int() const;
};
Quiet::operator int() const { printf("converted\n"); return n; }

template <class T> struct Box { T v; };

template <class T> int local(T a) { Box<T> b; b.v = a; (void)b; return b.v == a ? 1 : 0; }
template <class T> int param(const T &r) { T t = r; (void)t; (void)(r); return t.n + r.n; }

int main() {
    Quiet q = { 4 };
    printf("%d %d\n", local('a'), local(2.5));
    printf("%d\n", param(q));
    return 0;
}
