#include <cstdio>
#include <vector>
int main() {
    std::vector<int> v;
    v = {1, 2, 3};
    std::printf("%d\n", static_cast<int>(v.size()) + v[2]);
}
