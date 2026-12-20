#include <cstdio>
int copies = 0;
struct Z {
    int v;
    Z(int x) : v(x) {}
    Z(const Z &o, long = 0) : v(o.v + 3) { copies++; }
};
template <class T> int go(const T &v) { T keep(v); return keep.v; }
int main() {
    Z z(2);
    int r = go(z);
    printf("%d %d\n", r, copies);
    return 0;
}
