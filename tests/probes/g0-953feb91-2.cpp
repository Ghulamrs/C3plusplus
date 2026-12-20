#include <cstdio>
#include <memory>
#include <utility>
int made = 0, gone = 0;
struct Opt { bool on; int v; Opt(bool b, int x) : on(b), v(x) { made++; } Opt(const Opt &o) : on(o.on), v(o.v) { made++; } ~Opt() { gone++; } };
template <class T> struct Res { T v; bool ok; T *link; Res(const T &x, bool b, T *l = nullptr) : v(x), ok(b), link(l) {} };
template <class T> struct Find {
    T data[3];
    Res<T> at(int i) { if (i < 0) return Res<T>(data[0], false); if (i > 2) return Res<T>(data[2], false, nullptr); return Res<T>(data[i], true, &data[i]); }
    Opt opt(int i) const { return i ? Opt(true, (int)data[i]) : Opt(false, 0); }
    std::pair<Opt, bool> both(int i) const { return std::pair<Opt, bool>(Opt(i != 0, i), true); }
    template <class U> std::pair<U, T *> mt(U u) { return std::pair<U, T *>(u, nullptr); }
    bool takes(bool a, bool b = true, const T *p = nullptr) const { return a && b && p == nullptr; }
    int calls() const { return takes(true) + takes(false) * 2 + takes(true, false) * 4 + takes(true, true, nullptr) * 8 + takes(true, true, data) * 16; }
};
int main() {
    {
        Find<int> f = {{4, 5, 6}}; Find<double> d = {{1.5, 2.5, 3.5}};
        printf("%d %d %d %d %d %d\n", f.at(-1).ok, f.at(1).v, f.at(1).link == &f.data[1], f.at(9).link == 0, (int)d.at(2).v, d.at(5).ok);
        printf("%d %d %d %d\n", f.opt(0).on, f.opt(2).v, d.opt(1).on, f.both(3).first.v + f.both(0).first.on);
        printf("%d %d %d %d\n", f.mt('x').second == 0, d.mt(2).first, f.calls(), d.calls());
    }
    printf("%d\n", made - gone);
    return 0;
}
