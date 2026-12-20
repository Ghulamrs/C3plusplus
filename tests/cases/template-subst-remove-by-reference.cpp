#include <algorithm>
#include <cstdio>
#include <vector>
template <class E> int kept(const std::vector<E> &s) {
    std::vector<int> open(s.begin(), s.end());
    std::vector<int>::iterator last = std::remove(open.begin(), open.end(), 2);
    return static_cast<int>(last - open.begin());
}
int main() {
    std::vector<int> v(4);
    v[0] = 1; v[1] = 2; v[2] = 3; v[3] = 2;
    std::printf("%d\n", kept(v));
}
