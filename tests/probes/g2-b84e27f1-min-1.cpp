#include <cstdio>
#include <map>
template <class I> bool less(I a, I b) { return *a < *b; }
int main() {
    std::map<int, int> a;
    a[1] = 2; a[3] = 4;
    std::printf("%d\n", less(a.begin(), ++a.begin()));
    return 0;
}
