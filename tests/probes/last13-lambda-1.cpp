#include <cstdio>
#include <vector>
template <class E> struct Flow {
    std::vector<int> v; E bias;
    int a(int p) {
        int steps = 0; E local = bias;
        auto add = [&](int x) { steps++; return x + local + v[x]; };
        auto twice = [&](int x) { return add(x) + add(x); };
        return twice(p) * 100 + steps;
    }
    int b(int p) const {
        int k = p;
        auto byval = [k, this](int x) { return k * x + (int)v.size() + bias; };
        k = 100;
        auto mut = [k](int x) mutable { k += x; return k; };
        return byval(2) + mut(1) + mut(1);
    }
};
int main() {
    Flow<char> f; f.bias = 1; f.v.assign(4, 2);
    Flow<long> g; g.bias = 7; g.v.assign(5, 3);
    std::printf("%d %d %d %d\n", f.a(1), g.a(2), f.b(3), g.b(4));
    return 0;
}
