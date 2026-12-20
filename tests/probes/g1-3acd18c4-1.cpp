#include <algorithm>
#include <cstdio>
#include <numeric>
#include <vector>
template <class E> long long kept(const std::vector<E> &s) {
    std::vector<int> open(s.begin(), s.end());
    std::vector<double> dbl(s.begin(), s.end());
    std::vector<long long> wide(s.begin(), s.end());
    std::vector<char> chars(s.begin(), s.end());
    long long n = 0;
    n += std::count(open.begin(), open.end(), 2);
    n += std::find(open.begin(), open.end(), 3) - open.begin();
    n += std::count(dbl.begin(), dbl.end(), 2) * 10;
    n += std::count(dbl.begin(), dbl.end(), 2.0f) * 100;
    n += std::count(wide.begin(), wide.end(), 2) * 1000;
    n += std::count(chars.begin(), chars.end(), 2) * 10000;
    n += std::count(chars.begin(), chars.end(), '\002') * 100000;
    n += std::max(3, 4) + std::min(5, 6) * 2 + std::max(2.5, 1.5) * 4 + std::max('a', 'b');
    n += std::accumulate(open.begin(), open.end(), 0) + std::accumulate(dbl.begin(), dbl.end(), 0.5) * 2;
    std::fill(open.begin(), open.end(), 7);
    std::fill(dbl.begin(), dbl.end(), 7);
    wide[1] = 9;
    n += open[1] + static_cast<long long>(dbl[2]) + wide[1] + wide[3];
    std::vector<int>::iterator last = std::remove(open.begin(), open.end(), 7);
    return n * 10 + (last - open.begin());
}
int main() {
    std::vector<int> v(4);
    v[0] = 1; v[1] = 2; v[2] = 3; v[3] = 2;
    std::vector<short> w(v.begin(), v.end());
    std::printf("%lld %lld\n", kept(v), kept(w));
    return 0;
}
