// R5 (m8r5e60): vector's push_back(T &&) over a class with no constructor of its own - `T keep(std::move(v))` moves its bytes.
#include <cstdio>
#include <utility>
#include <vector>

struct Pod { int a; double b; char tag[3]; };
struct Pair { long long k; const char *name; };

int main() {
    std::vector<Pod> pods;
    for (int i = 0; i < 9; i++) {
        Pod p = { i, i * 1.5, { 'p', static_cast<char>('0' + i), 0 } };
        pods.push_back(std::move(p));
    }
    std::vector<Pair> pairs;
    for (int i = 0; i < 6; i++) {
        Pair q = { 100LL * i, i % 2 ? "odd" : "even" };
        pairs.push_back(std::move(q));
    }
    for (std::size_t i = 0; i < pods.size(); i++) std::printf("%d %.1f %s\n", pods[i].a, pods[i].b, pods[i].tag);
    for (std::size_t i = 0; i < pairs.size(); i++) std::printf("%lld %s\n", pairs[i].k, pairs[i].name);
    return 0;
}
