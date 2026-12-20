#include <cstdio>
#include <functional>
#include <string>
int cp = 0, dt = 0;
struct Add { int k; int operator()(int x) const { return x + k; } };
struct Big { long long a, b, c, d; long long operator()(long long x) const { return a + b + c + d + x; } };
struct Cnt { int k; Cnt(int x) : k(x) {} Cnt(const Cnt &o) : k(o.k) { cp++; } ~Cnt() { dt++; } int operator()(int x) const { return x * k; } };
static int twice(int x) { return 2 * x; }
struct Str { std::string s; int operator()(int x) const { return x + (int)s.size(); } };
int main() {
    int r[10];
    {
        std::function<int(int)> g, h, i, j, k;
        Add a = { 5 }; const Add ca = { 6 };
        g = a; r[0] = g(1);
        g = ca; r[1] = g(1);
        g = Add{ 7 }; r[2] = g(1);
        h = twice; r[3] = h(4);
        h = &twice; r[4] = h(5);
        Cnt c(3);
        i = c; r[5] = i(2);
        i = Cnt(4); r[6] = i(2);
        Str s; s.s = "abcd";
        j = s; r[7] = j(1);
        k = j; k = g; r[8] = k(10);
        std::function<long long(long long)> b; Big bg = { 1, 2, 3, 4 };
        b = bg; r[9] = (int)b(5);
    }
    for (int n = 0; n < 10; n++) std::printf("%d ", r[n]);
    std::printf("\n%d\n", cp - dt + 1);
    return 0;
}
