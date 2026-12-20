#include <cstdio>
struct Wide { long long v; Wide(int x) : v(x) {} };
struct Src { int n; operator Wide() const { return Wide(n * 3); } };
int main() {
    Src s = {4};
    printf("%lld %lld\n", Wide(s).v, static_cast<Wide>(s).v);
    return 0;
}
