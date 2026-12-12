#include <algorithm>
#include <cstdio>
#include <set>
#include <vector>

struct Desc {
    bool operator()(int a, int b) const { return a > b; }
};

int main() {
    std::set<int> s;
    for (int i = 1; i <= 9; i += 2) s.insert(i);
    std::set<int>::iterator lo = std::lower_bound(s.begin(), s.end(), 4);
    std::set<int>::iterator hi = std::upper_bound(s.begin(), s.end(), 5);
    std::printf("%d %d %d %d\n", *lo, *hi, int(std::binary_search(s.begin(), s.end(), 7)), int(std::binary_search(s.begin(), s.end(), 8)));
    std::vector<int> v;
    for (int i = 9; i >= 1; i -= 2) v.push_back(i);
    std::vector<int>::iterator a = std::lower_bound(v.begin(), v.end(), 6, Desc());
    std::vector<int>::iterator b = std::upper_bound(v.begin(), v.end(), 5, Desc());
    std::printf("%d %d %d %d\n", *a, *b, int(std::binary_search(v.begin(), v.end(), 3, Desc())), int(std::binary_search(v.begin(), v.end(), 4, Desc())));
}
