#include <cstdio>
template <class T> struct Init { T v = T(7); int w = sizeof(T); };
int main() {
    Init<int> i;
    Init<char> c;
    printf("%d %d %d %d\n", i.v, i.w, c.v, c.w);
    return 0;
}
