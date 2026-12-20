// std::set_union into a std::back_inserter: two sorted ranges merged into a vector, a value in both kept once.
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

int main() {
    const int a[] = { 1, 3, 3, 5, 9 };
    const int b[] = { 2, 3, 5, 10, 11 };
    std::vector<int> x(a, a + 5), y(b, b + 5), out;
    std::set_union(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(out));
    for (std::size_t i = 0; i < out.size(); i++) std::printf("%d ", out[i]);
    std::vector<int> none, left;
    std::set_union(x.begin(), x.end(), none.begin(), none.end(), std::back_inserter(left));
    std::back_insert_iterator<std::vector<int> > put = std::back_inserter(left);
    *put = 42;
    ++put;
    *put++ = 43;
    std::printf("| %d %d %d\n", (int)left.size(), left[5], left[6]);
    return 0;
}
