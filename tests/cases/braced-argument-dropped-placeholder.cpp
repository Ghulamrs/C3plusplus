// A braced argument in a dependent call is dropped unbuilt when the pattern is read; a plain
// argument later made at the same address is not a braced list (v(3) was refused as one).
#include <cstdio>
#include <vector>
template <class E> struct Flow {
    void build(const std::vector<E> &s) {
        struct Throw { int a; int b; };
        std::vector<Throw> throws;
        for (int k = 0; k < 3; ++k)
            throws.push_back({1, 2});
    }
};
struct Entry { int v; };
struct Odd { bool f(Entry e) { return e.v % 2 != 0; } };
int main() {
    std::vector<Entry> v(3);
    std::printf("%d\n", static_cast<int>(v.size()));
    return 0;
}
