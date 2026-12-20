#include <algorithm>
#include <cstdio>
#include <vector>
int main() {
    std::vector<int> v(3, 2);
    std::replace(v.begin(), v.end(), 2, 9);
    std::printf("%d\n", v[1]);
    return 0;
}
