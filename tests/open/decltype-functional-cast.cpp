// [expr.type.conv]/1: `decltype(e)(x)` and `decltype(e){x}` are functional casts, as `int(x)` and `int{x}` are.
#include <cstdio>
int main() {
    int k = 5;
    decltype(k)(4);
    std::printf("%d %d\n", decltype(k)(4.5), decltype(k){7});
    return 0;
}
