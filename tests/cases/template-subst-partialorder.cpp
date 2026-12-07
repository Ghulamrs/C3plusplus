// [temp.func.order]: T* is more specialized than T - a constructor template, a function template, a class template's
#include <stdio.h>

struct Box {
    int kind;
    template<class T> Box(T) : kind(1) {}
    template<class T> Box(T *) : kind(2) {}
};

template<class T> int pick(T) { return 1; }
template<class T> int pick(T *) { return 2; }

template<class U> struct Holder {
    int kind;
    template<class T> Holder(T) : kind(5) {}
    template<class T> Holder(T *) : kind(6) {}
};

int main() {
    int k = 7;
    const int c = 8;
    Box a(k);
    Box b(&k);
    Box d(&c);
    Holder<char> h(3);
    Holder<char> g(&k);
    printf("%d %d %d\n", a.kind, b.kind, d.kind);
    printf("%d %d %d\n", pick(k), pick(&k), pick(&c));
    printf("%d %d\n", h.kind, g.kind);
    return 0;
}
