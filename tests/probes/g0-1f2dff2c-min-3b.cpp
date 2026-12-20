#include <cstdio>
int copies = 0;
struct Z {
    int v;
    Z(int x) : v(x) {}
    Z(const Z &o, long = 0) : v(o.v + 3) { copies++; }
};
int main() {
    Z z(2);
    Z keep(z);
    Z k2 = z;
    printf("%d %d %d\n", keep.v, k2.v, copies);
    return 0;
}
