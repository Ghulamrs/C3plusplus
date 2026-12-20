#include <cstdio>
#include <vector>

template <class A> static std::vector<int> sizes(const A &a) {
    std::vector<int> t;
    const int n = static_cast<int>(a.size());
    t.push_back(n);
    return t;
}

int main() {
    std::vector<char> a(3);
    std::printf("%d\n", sizes(a)[0]);
    return 0;
}
