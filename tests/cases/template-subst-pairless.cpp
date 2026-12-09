// R5 (m8r5k35): <utility>'s operator< over two pairs - `a.first < b.first || (!(b.first < a.first) && a.second < b.second)` -
// made from the typed tree under the binding, for pairs of scalars and of a pointer.
#include <utility>
#include <cstdio>

int main() {
    std::pair<int, int> a(1, 2), b(1, 3), c(0, 9);
    std::printf("%d %d %d %d\n", a < b, b < a, c < a, a < a);
    std::pair<unsigned, long long> d(5u, -1LL), e(5u, 7LL);
    std::printf("%d %d %d %d\n", d < e, e < d, d > e, d <= e);
    int x[2] = { 0, 0 };
    std::pair<int *, char> p(x, 'a'), q(x + 1, 'a'), r(x, 'b');
    std::printf("%d %d %d %d\n", p < q, q < p, p < r, r >= p);
    std::pair<const int, double> m(2, 0.5), n(2, 1.5);
    std::printf("%d %d\n", m < n, n < m);
    return 0;
}
