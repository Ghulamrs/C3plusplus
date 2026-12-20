#include <cstdio>
struct Proxy { int *p; Proxy &operator=(int v) { *p = v * 2; return *this; } };
struct Proxied { int cells[8]; Proxy operator[](int k) { Proxy p = { &cells[k] }; return p; } };
int main() {
    Proxied px;
    px[1] = 4;
    std::printf("%d\n", px.cells[1]);
    return 0;
}
