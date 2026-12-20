#include <cstdio>

template <class E> struct Box {
    int v = 4;
    int get() const { return v; }
    int scaled(int k) const { return v * k; }
    int scaled(long k) const { return v * static_cast<int>(k) + 1; }
    template <class K> int use(K k) {
        v += 1;
        return get() + scaled(k);
    }
};

int main() {
    Box<int> b;
    const int a = b.use(3);
    const int c = b.use(2L);
    std::printf("%d %d\n", a, c);
}
