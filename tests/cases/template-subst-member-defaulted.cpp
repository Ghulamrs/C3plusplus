#include <cstdio>
#include <map>
struct Value { long a; Value() : a(7) {} };
struct Pushed {
    Value v; int at; int xmm;
    Pushed(Value v = Value(), int at = 0, int xmm = -1) : v(v), at(at), xmm(xmm) {}
};
int main() {
    std::map<long long, Pushed> temps;
    temps[3].at = 2;
    std::printf("%ld\n", temps[3].v.a + temps[3].at + temps[3].xmm + static_cast<long>(temps.size()));
}
