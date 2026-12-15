#include <stdio.h>
template <class T> struct Box { T v; };
template <class T, class U> T pick(U u) { return static_cast<T>(u.v); }
template <class T> T twice(T t) { return t + t; }
template <class T> int use(T t) {
    Box<Box<T> > nested;
    nested.v.v = t;
    Box<long> four;
    four.v = 4;
    return pick<int, Box<T>>(nested.v) + twice<int>(3) + pick<int>(four);
}
int main() {
    printf("%d %d\n", use(5), use<char>(1));
    return 0;
}
