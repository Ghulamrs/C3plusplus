// cx-m87ci: a `throw` whose operand's type waits for the binding - a parameter, an operator over one, a member of a bound
// class, a pointer: the made body forms the exception object under its arguments ([except.throw]/3).
#include <cstdio>

struct Reading { int level; double scale; };

template <class T> T checked(T v, T limit) {
    if (v > limit) throw v;
    return v;
}
template <class T> T scaled(T v) {
    if (v < 0) throw -v * 2 + 1;
    return v * 3;
}
template <class T> int level(const T &r) {
    if (r.level > 9) throw r.level;
    if (r.scale < 0) throw r.scale;
    return r.level;
}
template <class T> T *present(T *p) {
    if (p == 0) throw p;
    return p;
}
template <class T> struct Gauge {
    T top;
    T read(T v) const;
};
template <class T> T Gauge<T>::read(T v) const {
    if (v > top) throw v - top;
    return v;
}

int main() {
    try { printf("%d\n", checked(3, 5)); checked(8, 5); } catch (int e) { printf("int %d\n", e); }
    try { checked(2.5, 1.5); } catch (double e) { printf("double %.1f\n", e); }
    try { checked('q', 'c'); } catch (char e) { printf("char %c\n", e); }
    try { printf("%d\n", scaled(4)); scaled(-4); } catch (int e) { printf("int %d\n", e); }
    try { scaled(-1.5); } catch (double e) { printf("double %.1f\n", e); }
    try { signed char c = -3; scaled(c); } catch (int e) { printf("int %d\n", e); }
    Reading hot = { 12, 1.0 }, odd = { 2, -0.5 }, fine = { 4, 2.0 };
    try { printf("%d\n", level(fine)); level(hot); } catch (int e) { printf("int %d\n", e); }
    try { level(odd); } catch (double e) { printf("double %.1f\n", e); }
    int cell = 6;
    int *none = 0;
    try { printf("%d\n", *present(&cell)); present(none); } catch (int *q) { printf("null %d\n", q == 0); }
    Gauge<int> g = { 10 };
    Gauge<double> h = { 0.5 };
    try { printf("%d\n", g.read(7)); g.read(14); } catch (int e) { printf("int %d\n", e); }
    try { h.read(2.0); } catch (double e) { printf("double %.1f\n", e); }
    return 0;
}
