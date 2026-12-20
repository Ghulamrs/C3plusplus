#include <cstdio>
#include <vector>
int byConst = 0, byRval = 0, byLval = 0;
template <class T> int pick(const T &a, const T &b) { ++byConst; return static_cast<int>(a < b ? a : b); }
template <class T> const T &same(const T &x) { return x; }
template <class T> T twice(const T &x) { return x + x; }
template <class T> int which(const T &) { ++byConst; return 1; }
template <class T> int which(T &) { ++byLval; return 2; }
template <class T> int fwd(T &&x) { ++byRval; return static_cast<int>(sizeof(x)); }
template <class T, class U> long long mixed(const T &a, const U &b) { return static_cast<long long>(a) * 100 + static_cast<long long>(b) + sizeof(T) * 10000 + sizeof(U) * 1000000; }
template <class T> int ptr(const T &p) { return *p; }
template <class T> int size(const T &, int extra = 3) { return static_cast<int>(sizeof(T)) + extra; }
enum Color { Red = 4, Blue = 9 };
static int g = 12;
template <class E> long long k1(const std::vector<E> &s) {
    int local = 5;
    const int clocal = 6;
    long long n = static_cast<long long>(s.size());
    n += pick(3, 4) + pick(2.5, 1.5) + pick('a', 'b') + pick(7LL, 5LL) + pick(local, 9) + pick(clocal, local);
    n += pick(Red, Blue) + pick(-1, 1) + pick(1u, 2u) + pick(true, false);
    return n;
}
template <class E> long long k2(const std::vector<E> &s) {
    int local = 5;
    long long n = static_cast<long long>(s.size());
    n += same(11) + same(local) + twice(4) + twice(local + 1);
    return n;
}
template <class E> long long k3(const std::vector<E> &s) {
    int local = 5;
    const int clocal = 6;
    long long n = static_cast<long long>(s.size());
    n += which(3) * 1000 + which(local) * 10000 + which(clocal) * 100000 + which(local + 0) * 1000000;
    return n;
}
template <class E> long long k4(const std::vector<E> &s) {
    int local = 5;
    long long n = static_cast<long long>(s.size());
    n += fwd(3) + fwd(local) + fwd(2.5) + fwd('c');
    return n;
}
template <class E> long long k5(const std::vector<E> &s) {
    int local = 5;
    long long n = static_cast<long long>(s.size());
    n += mixed(2, 3.5) + mixed('a', 7LL) + mixed(local, true);
    return n;
}
template <class E> long long k6(const std::vector<E> &s) {
    int local = 5;
    long long n = static_cast<long long>(s.size());
    n += ptr(&g) + ptr(&local) + size(Blue) + size(3LL, 1) + size(nullptr);
    return n;
}
template <class E> long long kept(const std::vector<E> &s) { return k1(s) + k2(s) * 3 + k3(s) * 5 + k4(s) * 7 + k5(s) * 11 + k6(s) * 13; }
int main() {
    std::vector<int> v(4);
    long long a = kept(v);
    std::printf("%lld %d %d %d\n", a, byConst, byRval, byLval);
    return 0;
}
