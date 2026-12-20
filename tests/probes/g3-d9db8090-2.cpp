#include <cstdio>
int tmp = 0;
struct Wide { long long v; Wide(int x) : v(x * 2LL) { tmp++; } Wide(double x) : v((long long)(x * 4)) { tmp++; } Wide() : v(0) {} };
template <class T> struct Bag {
    T items[6]; int n; long long refsum;
    Bag() : n(0), refsum(0) {}
    void add(const T &v) { items[n++] = v; }
    void addR(T &&v) { items[n++] = v; }
    void two(const T &a, T &&b) { items[n++] = a; items[n++] = b; }
    void keep(const T &v) { refsum += (long long)(&v != 0); items[n++] = v; }
    void byval(T v) { items[n++] = v; }
    template <class It> Bag(It first, It last) : n(0), refsum(0) { for (; first != last; ++first) add(*first); }
    template <class It> void rv(It first, It last) { for (; first != last; ++first) addR(*first); }
    template <class It> void pairs(It first, It last) { for (; first != last; ++first) two(*first, *first); }
    template <class It> void mixed(It first, It last) { for (; first != last; ++first) { keep(*first + 1); byval(*first); add(first[0]); } }
    template <class U> void one(const U &u) { add(u); addR(u); }
    template <class U> void ptr(U *u) { add(*u); this->add(u[1]); }
};
int main() {
    const short ss[] = { 4, 5, 6 }; const int is[] = { 70000, -1 }; const double ds[] = { 2.75, -1.5 }; const char cs[] = { 'a', 'b' }; const unsigned us[] = { 4000000000u, 7 }; float fs[] = { 1.5f, 2.5f };
    Bag<double> b(ss, ss + 3); b.rv(is, is + 2); Bag<long long> l(us, us + 2); l.pairs(cs, cs + 2); Bag<int> i(ds, ds + 2); i.mixed(cs, cs + 1); i.one(2.9f);
    Bag<unsigned char> u(is, is + 2); u.ptr(ss); u.one(300L); Bag<float> f(is, is + 1); f.ptr(ds); Bag<short> s(fs, fs + 2); s.pairs(us + 1, us + 2);
    Bag<Wide> w(is, is + 1); w.rv(ds, ds + 2); w.one(5);
    Bag<bool> bb(ds, ds + 2); bb.one(0); bb.one(256);
    std::printf("%g %g %g %g %d | %lld %lld %lld %lld %d | %d %d %d %d %d %d %d %d\n", b.items[0], b.items[2], b.items[3], b.items[4], b.n, l.items[0], l.items[1], l.items[2], l.items[5], l.n, i.items[0], i.items[1], i.items[2], i.items[3], i.items[4], i.items[5], i.items[6 - 1], i.n);
    std::printf("%d %d %d %d %d %d | %g %g %g | %d %d %d %d | %lld %lld %lld %lld %d | %d%d%d%d%d%d\n", u.items[0], u.items[1], u.items[2], u.items[3], u.items[4], u.n, (double)f.items[0], (double)f.items[1], (double)f.items[2], s.items[0], s.items[1], s.items[2], s.n,
        w.items[0].v, w.items[1].v, w.items[2].v, w.items[3].v, tmp, (int)bb.items[0], (int)bb.items[1], (int)bb.items[2], (int)bb.items[3], (int)bb.items[4], (int)bb.items[5]);
    return 0;
}
