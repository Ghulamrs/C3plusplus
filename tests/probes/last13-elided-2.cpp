#include <cstdio>
#include <vector>
#include <string>
template <class E> struct Flow {
    std::vector<int> idom;
    std::vector<int> next(int b) const { std::vector<int> out; out.push_back(idom[b]); return out; }
    std::string name(int b) const { return std::string(b, 'x'); }
    int walk(int a) {
        const std::vector<int> s = next(a);
        std::string n = name(a);
        std::vector<int> t = next(a + 1);
        t.push_back(7);
        try { if (a == 3) throw 5; } catch (int k) { return s[0] + (int)n.size() + (int)t.size() + k; }
        return s[0] + (int)n.size() + (int)t.size();
    }
};
int main() {
    Flow<char> f; int v[] = { 0, 0, 1, 1, 2, 2 }; f.idom.assign(v, v + 6);
    long sum = 0;
    for (int r = 0; r < 20000; r++) sum += f.walk(3) + f.walk(4);
    std::printf("%ld\n", sum);
    return 0;
}
