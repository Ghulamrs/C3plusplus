#include <cstdio>
#include <vector>

template <class E> struct Flow {
    std::vector<int> idom;
    std::vector<int> next(int b) const {
        std::vector<int> out;
        out.push_back(idom[b]);
        return out;
    }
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
