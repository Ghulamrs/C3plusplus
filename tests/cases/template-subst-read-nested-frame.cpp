// A member made from its read where the read alone opened a nested frame: reading `std::vector<int>(1, v)` it took the
// iterator-pair constructor template and made it there, which the binding's choice never makes.
#include <cstdio>
#include <vector>

template <class E> struct Flow {
    std::vector<int> idom;
    std::vector<int> next(int b) const { return std::vector<int>(1, idom[b]); }
    int walk(int a) {
        const std::vector<int> s = next(a);
        return s[0];
    }
};

int main() {
    Flow<char> f;
    int v[] = { 0, 0, 1, 1, 2 };
    f.idom.assign(v, v + 5);
    std::printf("%d %d\n", f.walk(3), f.walk(4));
    return 0;
}
