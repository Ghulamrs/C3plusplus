#include <cstdio>
#include <map>
template <class C> int order() {
    std::map<int, int, C> m;
    m[2] = 1; m[5] = 3;
    return m.begin()->first;
}
int main() {
    std::printf("%d\n", order<std::less<int> >());
    return 0;
}
