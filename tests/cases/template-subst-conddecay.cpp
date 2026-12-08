// A member of a class template whose `?:` has an array arm and a pointer arm: [expr.cond]/6 decays the array.
#include <stdio.h>

template <class T> struct Buf {
    T own[4];
    const T *pick(bool mine, const T *other) const;
    int len(bool mine, const T *other) const;
};

template <class T> const T *Buf<T>::pick(bool mine, const T *other) const { return mine ? own : other; }
template <class T> int Buf<T>::len(bool mine, const T *other) const {
    const T *p = mine ? own : other;
    int n = 0;
    while (p[n] != 0) n++;
    return n;
}

int main() {
    Buf<char> b;
    b.own[0] = 'a'; b.own[1] = 'b'; b.own[2] = 0;
    const char *s = "xyz";
    printf("%s %s %d %d\n", b.pick(true, s), b.pick(false, s), b.len(true, s), b.len(false, s));
    return 0;
}
