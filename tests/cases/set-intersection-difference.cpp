// std::set_intersection and std::set_difference of two sorted ranges into a std::back_inserter.
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

int main() {
    const int a[] = { 1, 3, 3, 5, 9 };
    const int b[] = { 2, 3, 3, 5, 10 };
    std::vector<int> x(a, a + 5), y(b, b + 5), both, only;
    std::set_intersection(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(both));
    std::set_difference(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(only));
    for (std::size_t i = 0; i < both.size(); i++) std::printf("%d ", both[i]);
    std::printf("|");
    for (std::size_t i = 0; i < only.size(); i++) std::printf(" %d", only[i]);
    std::printf("\n");
    return 0;
}
