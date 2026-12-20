// A braced list of vectors whose elements are written objects, not braced lists, or a mix of the two: each written
// vector is copied or moved into the list, each braced one built through its own initializer_list.
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> three(3, 4);
    std::vector<std::vector<int> > a{ std::vector<int>(), std::vector<int>(2, 7), three };
    std::vector<std::vector<int> > mixed{ { 1, 2 }, three };
    std::printf("%d %d %d %d | %d %d %d\n", (int)a.size(), (int)a[0].size(), a[1][1], a[2][2], (int)mixed.size(),
                mixed[0][1], (int)mixed[1].size());
    return 0;
}
