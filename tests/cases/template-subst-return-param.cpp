#include <cstdio>
#include <vector>

template <class T> static T keep(T a) { return a; }

int main() {
    std::vector<int> a(3);
    std::printf("%d\n", static_cast<int>(keep(a).size()));
    return 0;
}
