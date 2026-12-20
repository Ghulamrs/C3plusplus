#include <cstdio>
#include <new>
#include <utility>
int cp = 0, mv = 0;
struct Two { Two(int x, long y) : a(x), b(y) {} int a; long b; };
struct Cnt { int v; Cnt(int x) : v(x) {} Cnt(const Cnt &o) : v(o.v + 10) { cp++; } Cnt(Cnt &&o) : v(o.v + 100) { o.v = -1; mv++; } };
struct Mix { Mix(Cnt a, const Cnt &b, double d) : v(a.v * 1000 + b.v + (int)d) {} int v; };
struct Three { Three(char a, long long b, float c) : s(a + b + (long long)c) {} long long s; };
template <class T, class... A> void build(T *items, int n, A &&... a) { new (items + n) T(std::forward<A>(a)...); }
template <class T, class... A> T *at(T *items, int n, A &&... a) { return new (&items[n]) T(std::forward<A>(a)...); }
template <class T, class... A> T *off(char *raw, int n, A &&... a) { return new (raw + n * sizeof(T)) T(std::forward<A>(a)...); }
template <class T, class... A> T *sub(T *end, int back, A &&... a) { return new (end - back) T(std::forward<A>(a)...); }
template <class T, class... A> T *sel(T *x, T *y, bool first, A &&... a) { return new (first ? x : y) T(std::forward<A>(a)...); }
template <class T, class... A> T *inc(T *&cur, A &&... a) { return new (cur++) T(std::forward<A>(a)...); }
template <class T> struct Vec {
    alignas(16) char raw[4 * 32]; int n;
    Vec() : n(0) {}
    T *data() { return reinterpret_cast<T *>(raw); }
    template <class... A> T &emplace(A &&... a) { new (data() + n) T(std::forward<A>(a)...); return data()[n++]; }
    template <class... A> T &emplaceAt(int i, A &&... a) { return *new (data() + (i * 1 + 0)) T(std::forward<A>(a)...); }
};
int main() {
    alignas(16) char buf[6 * sizeof(Two)]; Two *t = reinterpret_cast<Two *>(buf), *cur = t + 4;
    build(t, 0, 3, 40L); at(t, 1, 5, 60L); off<Two>(buf, 2, (short)7, 80); sub(t + 6, 3, 9, 100L); sel(t + 4, t + 5, false, 11, 120L); inc(cur, 13, 140L);
    alignas(8) char m[2 * sizeof(Mix)]; Mix *mm = reinterpret_cast<Mix *>(m); Cnt c1(1), c2(2);
    build(mm, 0, c1, c2, 3.5); build(mm, 1, std::move(c1), Cnt(5), 7);
    Vec<Three> v; v.emplace('a', 5LL, 2.5f); v.emplace((char)1, 2LL, 3.0f); Three &r = v.emplaceAt(2, 'b', -100LL, 0.5f);
    Vec<int> vi; vi.emplace(4); vi.emplace(); int &ri = vi.emplaceAt(2, 'c');
    std::printf("%d %ld %d %ld %d %ld %d %ld %d %ld %d %ld %d\n", t[0].a, t[0].b, t[1].a, t[1].b, t[2].a, t[2].b, t[3].a, t[3].b, t[5].a, t[5].b, t[4].a, t[4].b, (int)(cur - t));
    std::printf("%d %d %lld %lld %lld %d %d %d %d %d %d\n", mm[0].v, mm[1].v, v.data()[0].s, v.data()[1].s, r.s, vi.data()[0], vi.data()[1], ri, v.n, cp, mv);
    return 0;
}
