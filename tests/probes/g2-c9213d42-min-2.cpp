#include <cstdio>
#include <vector>
struct Src { std::vector<int> values; };
template <class R> int brk(const R &r) {
    int s = 0;
    for (const int &x : r.values) { s += x; }
    return s;
}
int main() {
    Src s;
    s.values.push_back(2); s.values.push_back(8);
    std::printf("%d\n", brk(s));
    return 0;
}
