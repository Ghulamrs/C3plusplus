#include <cstdio>

struct Counter {
    int n_;
    Counter() : n_(0) {}
    template <class... A> int add(int by, A...) {
        n_ += by + static_cast<int>(sizeof...(A));
        return n_;
    }
};

int main() {
    Counter c;
    const int a = c.add(2);
    const int b = c.add(3, 'x');
    const int d = c.add(4, 1, 2.5);
    std::printf("%d %d %d %d\n", a, b, d, c.n_);
    return 0;
}
