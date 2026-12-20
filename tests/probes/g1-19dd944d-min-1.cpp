#include <cstdio>
#include <vector>
int main() {
    std::vector<int> v(2, 1);
    v.insert(v.begin(), 2, 8);
    std::printf("%d %d\n", static_cast<int>(v.size()), v[0]);
    return 0;
}
