// A local class of a function template or of a class template's member, its data members over the parameter ([temp.dep.type]/8,
// [class.local]): laid out for each instance, by name, through a pointer, copied, in an array.
#include <cstdio>
struct Pair { short a; double b; };
template <class T> T kept(T x) { struct Slot { char tag; T value; }; Slot s; s.tag = 'k'; s.value = x; return s.value; }
template <class T> int apart() { struct Slot { char tag; T value; }; return static_cast<int>(sizeof(Slot)); }
template <class T> T swapped(T a, T b) {
    struct Two { T first; int count; T both[2]; };
    Two t;
    Two *p = &t;
    t.first = a;
    p->count = 2;
    p->both[1] = b;
    p->both[0] = t.first;
    Two copy = t;
    return copy.both[1] * copy.count - copy.both[0];
}
template <class T> int plain(T x) { struct Count { int n; }; Count c; c.n = 4; return c.n + static_cast<int>(x); }
template <class T> struct Holder {
    T last;
    T turn(T x) {
        struct Saved { T was; bool set; };
        Saved s;
        s.was = last;
        s.set = true;
        last = x;
        return s.set ? s.was : x;
    }
};
template <class T> double inside(const T &x) { struct Wrap { T held; int k; }; Wrap w; w.held = x; w.k = 3; return w.held.b * w.k + w.held.a; }
int main() {
    std::printf("%d %g %c\n", kept(7), kept(2.5), kept('q'));
    std::printf("%d %d %d\n", apart<char>(), apart<int>(), apart<short>());
    std::printf("%d %g\n", swapped(3, 10), swapped(0.5, 4.25));
    std::printf("%d %d\n", plain(1), plain(2.75));
    Holder<int> h = {5};
    Holder<double> d = {1.25};
    const int one = h.turn(6), two = h.turn(8);
    std::printf("%d %d %d %g %g\n", one, two, h.last, d.turn(3.5), 0.5);
    Pair p = {4, 1.5};
    std::printf("%g\n", inside(p));
    return 0;
}
