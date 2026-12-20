#include <cstdio>
#include <vector>
struct Entry { int v; };
template <class E> int build(const E &e) {
    struct Throw { E entry; int call; };
    std::vector<Throw> throws;
    throws.push_back(Throw{e, 4});
    return throws[0].entry.v + throws[0].call;
}
int main() {
    Entry e = { 3 };
    std::printf("%d\n", build(e));
    return 0;
}
