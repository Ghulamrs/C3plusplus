#include <new>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct Name {
    char *s;
    Name(const char *t) : s(new char[strlen(t) + 1]) { strcpy(s, t); }
    Name(const Name &o) : s(new char[strlen(o.s) + 1]) { strcpy(s, o.s); }
    ~Name() { delete[] s; }
};

template <class A, class B>
struct Two {
    A a;
    B b;
    Two(const A &x, const B &y) : a(x), b(y) {}
    template <class U, class V> Two(const Two<U, V> &o) : a(o.a), b(o.b) {}
};

template <class T>
struct Slots {
    T *items;
    int n;
    Slots() : items((T *)malloc(4 * sizeof(T))), n(0) {}
    void add(const T &v) { new (items + n) T(v); n++; }
    void again(const T &v) { T keep(v); add(keep); }
    ~Slots() {
        while (n > 0) items[--n].~T();
        free(items);
    }
};

int main() {
    Slots<Two<Name, long long> > s;
    Two<Name, long long> p("first", 7);
    s.add(p);
    s.add(Two<Name, long long>("second", 9));
    s.again(p);
    printf("%s %lld %s %lld %s %lld\n", s.items[0].a.s, s.items[0].b, s.items[1].a.s, s.items[1].b, s.items[2].a.s, s.items[2].b);
    return 0;
}
