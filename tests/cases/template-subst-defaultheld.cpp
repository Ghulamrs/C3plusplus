// R5 (m8r5e36): a class template's member reads `vector<int> v(n, -1)`, whose iterator-range constructor's default
// `enable_if<!is_integral<It>::value>` names is_integral<int> held by the read - made below the read, and the read made again.
#include <cstdio>
#include <vector>

template <class E>
struct Flow {
    E base;
    int sum() {
        const int n = 4;
        std::vector<int> order, post(n, -1);
        std::vector<int> next(n, 0);
        for (int i = 0; i < n; i++) order.push_back(i + static_cast<int>(base));
        int s = 0;
        for (int i = 0; i < n; i++) s += order[i] + post[i] + next[i];
        return s;
    }
};

int main() {
    Flow<int> f;
    f.base = 10;
    Flow<char> g;
    g.base = 1;
    std::printf("%d %d\n", f.sum(), g.sum());
    return 0;
}
