#include <cstdio>
#include <cstddef>
#include <utility>
struct Pick {
    int which; long long v;
    Pick(int x, bool b) : which(1), v(x + b) {}
    Pick(int x, int i) : which(2), v(x + i) {}
    Pick(int x, const char *p) : which(3), v(x + (p == 0)) {}
    Pick(int x, double d) : which(4), v(x + (int)d) {}
    Pick(int x, std::nullptr_t) : which(5), v(x) {}
};
struct PtrOnly { int which; PtrOnly(int *p) : which(p ? 1 : 2) {} PtrOnly(bool b) : which(b ? 3 : 4) {} };
struct Three { bool a; void *p; long l; Three(bool x, void *q, long y) : a(x), p(q), l(y) {} };
template <class T> struct Holder {
    typedef Pick found;
    T a[2];
    found t() { return found(a[0], true); }
    found f() { return found(a[1], false); }
    found n() { return found(a[0], nullptr); }
    found z() { return found(a[1], 0); }
    found c() { return found(a[0], 'c'); }
    found d() { return found(a[1], 1.5); }
    PtrOnly p1() { return PtrOnly(nullptr); }
    PtrOnly p2() { return PtrOnly(false); }
    PtrOnly p3() { return PtrOnly(true); }
    Three three() { return Three(true, nullptr, false); }
    std::pair<T, bool> pb() { return std::pair<T, bool>(a[0], !false); }
    std::pair<T *, T *> pn() { return std::pair<T *, T *>(nullptr, a + 1); }
    std::pair<bool, long> conv() { return std::pair<bool, long>(true, true); }
};
template <class H> void show(H h) {
    printf("%d%d%d%d%d%d %lld %lld %lld %d%d%d ", h.t().which, h.f().which, h.n().which, h.z().which, h.c().which, h.d().which, h.t().v, h.f().v, h.d().v, h.p1().which, h.p2().which, h.p3().which);
    printf("%d %d %ld %d %d %d %ld\n", h.three().a, h.three().p == 0, h.three().l, (int)h.pb().first + h.pb().second, h.pn().first == 0, (int)*h.pn().second, h.conv().second + h.conv().first);
}
int main() {
    Holder<int> h = {{7, 8}}; Holder<char> c = {{'a', 'b'}}; Holder<short> s = {{-1, -2}};
    show(h); show(c); show(s);
    return 0;
}
