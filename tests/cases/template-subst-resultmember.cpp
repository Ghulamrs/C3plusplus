// R5-b: a data member reached through a call's result, `f().m` and `f()->m`, in a body made under the binding.
#include <cstdio>

struct P { int x; double y; };
struct H {
    P p;
    P &get() { return p; }
    P *ptr() { return &p; }
    P copy() const { return p; }
};

template <class T> int byRef(T &h) { return h.get().x + h.ptr()->x; }
template <class T> double byValue(const T &h) { return h.copy().y; }
template <class T> void set(T &h, int v) { h.get().x = v; h.ptr()->y = v * 2.5; }

int main() {
    H h;
    h.p.x = 3;
    h.p.y = 1.5;
    std::printf("%d %g\n", byRef(h), byValue(h));
    set(h, 7);
    std::printf("%d %g\n", byRef(h), byValue(h));
    return 0;
}
