#include <cstdio>
int dtors = 0;
struct D { int v; ~D() { dtors++; } static D make(int x) { D d = {x}; return d; } };
int dt(bool b) { D d = b ? D::make(1) : D::make(2); return d.v; }
int main() {
    int r = dt(true) + dt(false) * 10;
    printf("%d %d\n", r, dtors > 0);
    return 0;
}
