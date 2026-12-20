// [temp.deduct.call]/3 with [basic.type.qualifier]/5: `const T &` given a `const char[3]` deduces T as `char[3]`.
#include <cstdio>
template <class T> int size(const T &t) { T copy; copy[0] = t[0]; return static_cast<int>(sizeof(copy)) + (copy[0] == 'a'); }
template <class T> int first(const T &t) { T copy; copy[0] = 7; copy[1] = t[1]; return copy[0] + copy[1]; }
int main() {
    const int two[2] = {1, 2};
    std::printf("%d %d\n", size("ab"), first(two));
    return 0;
}
