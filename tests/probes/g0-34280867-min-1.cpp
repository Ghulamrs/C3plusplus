#include <cstdio>
struct Arr { int a[2]; int z; };
int main() {
    int t = 5;
    Arr a = Arr{{t, 2}, 3};
    printf("%d\n", a.a[0] + a.a[1] + a.z);
    return 0;
}
