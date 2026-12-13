#include <stdio.h>
#include <map>
#include <utility>
struct Value { int kind = 1; long long k = 0; };
struct Pushed { Value v; int at; Pushed(Value v = Value(), int at = 0) : v(v), at(at) {} };
int main() {
    std::pair<const long long, Pushed> a;
    std::map<long long, Pushed> m;
    m[3].at = 4;
    printf("%d %d %d\n", a.second.at, m[3].at, m[3].v.kind);
}
