#include <cstdio>
#include <utility>
struct Key { int a; Key(int x = 0) : a(x) {} Key(const Key &o) : a(o.a) {} Key(Key &&o) : a(o.a) {} };
int main() {
    std::pair<Key, long long> p = std::make_pair(Key(2), 5LL);
    std::printf("%d %lld\n", p.first.a, p.second);
    return 0;
}
