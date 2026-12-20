#include <cstdio>
#include <vector>
template <class R> int brk(const R &r) {
    int s = 0;
    for (const int &x : r) { s += x; }
    return s;
}
int main() {
    std::vector<int> s;
    s.push_back(2); s.push_back(8);
    std::printf("%d\n", brk(s));
    return 0;
}
