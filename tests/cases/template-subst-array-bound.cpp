#include <cstdio>

template <class T> static int first(const T &a) { return a[0] + a[2]; }
template <class T> static T &&pass(T &t) { return static_cast<T &&>(t); }

int main() {
    int v[3] = {4, 1, 2};
    const char *s = pass("abc");
    std::printf("%d %s\n", first(v), s);
    return 0;
}
