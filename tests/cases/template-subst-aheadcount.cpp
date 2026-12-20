#include <cstdio>

template <class T> struct Box {
    T v[4];
    int n;
    int last() const { return n > 0 ? static_cast<int>(v[n - 1]) : -1; }
};

int main() {
    Box<long> b = { { 4, 5, 6, 0 }, 3 };
    const int top = b.last();
    std::printf("%d\n", top);
    return 0;
}
