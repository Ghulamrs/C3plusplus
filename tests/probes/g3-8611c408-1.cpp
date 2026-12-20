#include <cstdio>
#include <chrono>
#include <map>
#include <set>
#include <string>
int main() {
    using namespace std::chrono;
    typedef time_point<steady_clock, milliseconds> point;
    typedef time_point<system_clock, duration<double> > fpoint;
    point a(milliseconds(2500)), b(milliseconds(700)), c(milliseconds(2500));
    fpoint x(duration<double>(1.5)), y(duration<double>(1.25));
    std::map<std::string, long long> m; m["a"] = 1; m["b"] = 2; m["c"] = 3;
    std::set<double> s; s.insert(2.5); s.insert(-1.0);
    long long sum = 0; double ds = 0;
    for (std::map<std::string, long long>::reverse_iterator i = m.rbegin(); i != m.rend(); ++i) sum = sum * 10 + i->second;
    for (std::set<double>::reverse_iterator i = s.rbegin(); i != s.rend(); ++i) ds = ds * 10 + *i;
    std::map<std::string, long long>::const_reverse_iterator ci = m.rbegin(), ce = m.rend();
    int n = 0; for (; ci != ce; ++ci) n++;
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d %lld %g %d\n", (int)(a == c), (int)(a == b), (int)(a != b), (int)(a != c), (int)(b < a), (int)(a < b), (int)!(c < a), (int)(b < a), (int)!(b < a),
        (int)(x == y), (int)(x != y), (int)(y < x), sum, ds, n);
    return 0;
}
