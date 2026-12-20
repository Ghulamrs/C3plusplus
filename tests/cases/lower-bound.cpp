// std::lower_bound: the first element not less than the value, in a sorted vector - an equal run's first, past the end
// when every element is less, and the start when none is.
#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    std::vector<std::size_t> v;
    const std::size_t at[] = { 2, 4, 4, 4, 9, 15 };
    for (std::size_t i = 0; i < 6; i++) v.push_back(at[i]);
    const std::size_t asks[] = { 0, 2, 3, 4, 5, 15, 16 };
    for (std::size_t i = 0; i < 7; i++) {
        std::vector<std::size_t>::const_iterator k = std::lower_bound(v.begin(), v.end(), asks[i]);
        std::printf("%d ", static_cast<int>(k - v.begin()));
    }
    std::vector<int> none;
    std::printf("%d\n", static_cast<int>(std::lower_bound(none.begin(), none.end(), 1) - none.begin()));
    return 0;
}
