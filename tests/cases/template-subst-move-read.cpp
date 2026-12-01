// std::move over an int from a template body, where another body's read holds a non-dependent std::move(g):
// the read's remove_reference<int &> is held, not made, so the instantiations below make it once (-templates=subst).
#include <cstdio>
#include <utility>
int g = 7;
template <class T> struct Box {
    T items[3];
    T one;
    void a();
    void b();
    int c() const;
};
template <class T> void Box<T>::a() { items[0] = std::move(items[1]); }
template <class T> void Box<T>::b() { one = std::move(one); }
template <class T> int Box<T>::c() const { return std::move(g) + 1; }
template <class T> void slide(T *p) { p[0] = std::move(p[1]); }
template <class T> T twice(T &t) { T u = std::move(t); return u + u; }
int main() {
    Box<int> x;
    x.items[1] = 3; x.one = 4; x.items[0] = 0;
    x.a();
    std::printf("%d\n", x.items[0]);
    x.b();
    std::printf("%d\n", x.one);
    std::printf("%d\n", x.c());
    int d[2] = { 1, 2 };
    slide(d);
    std::printf("%d\n", d[0]);
    long long w = 21;
    std::printf("%d\n", static_cast<int>(twice(w)));
    return 0;
}
