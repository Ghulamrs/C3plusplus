// A template body's `*o = v` where `o` is a class whose operator* returns its own object: the assignment is that
// class's operator=, made the same way read or replayed.
#include <stdio.h>

struct Sink { int n = 0; void push_back(int v) { n += v; } };
template <class C> struct Put {
    C *c;
    Put &operator=(int v) { c->push_back(v); return *this; }
    Put &operator*() { return *this; }
    Put &operator++() { return *this; }
};
template <class In, class Out> Out copyTo(In a, In b, Out o) {
    for (; a != b; ++a) { *o = *a; ++o; }
    return o;
}

int main() {
    int x[] = { 1, 2, 3 };
    Sink s;
    Put<Sink> p = { &s };
    copyTo(x, x + 3, p);
    printf("%d\n", s.n);
    return 0;
}
