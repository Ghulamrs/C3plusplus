#include <cstdio>
struct Ver { int major; };
template <class T> T &&fwd(T &a) { return static_cast<T &&>(a); }
Ver &&plain(Ver &a) { return static_cast<Ver &&>(a); }
int main() {
    Ver a; a.major = 1;
    Ver &f = fwd(a);
    Ver &g = plain(a);
    int i = 2;
    int &r = static_cast<int &&>(i);
    std::printf("%d %d %d\n", f.major, g.major, r);
    return 0;
}
