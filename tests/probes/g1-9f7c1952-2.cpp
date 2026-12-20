#include <cstdio>
#include <vector>
int copies = 0, dtors = 0;
struct Tr { int v; Tr(int x = 0) : v(x) {} Tr(const Tr &o) : v(o.v) { ++copies; } ~Tr() { ++dtors; } };
struct Base {
    template <class T> static int stat(T v) { return static_cast<int>(v) + 1; }
    template <class T> static Tr make(T v) { return Tr(static_cast<int>(v) * 2); }
    template <class T> static int take(Tr t, T extra) { return t.v + static_cast<int>(extra); }
    template <class T> static const T &pass(const T &v) { return v; }
    template <class T> static void fill(std::vector<T> &out, T v, int n) { for (int i = 0; i < n; ++i) out.push_back(v); }
    template <class T> static T *addr(T &v) { return &v; }
};
struct Derived : Base {
    int k;
    int use() const { return stat(k) + Base::stat(2.5) + Derived::stat('a') + make(k).v + take(Tr(3), k); }
    template <class T> int viaTemplate(T x) const { return stat(x) + make(x).v + take(Tr(1), x) + pass(k); }
    template <class T> static int chain(T x) { return stat(stat(x)) + Base::make(stat(x)).v; }
};
int main() {
    {
        Derived d; d.k = 5;
        std::vector<int> ints; std::vector<double> dbls;
        Base::fill(ints, 3, 4);
        Derived::fill(dbls, 1.5, 2);
        int local = 9;
        int *p = Base::addr(local);
        *p += 1;
        Tr t = Base::make(4.9);
        int a = d.use(), b = d.viaTemplate(2), c = d.viaTemplate(3.7), e = Derived::chain(6), f = Base::take(t, 1L);
        std::printf("%d %d %d %d %d %d %d %d %d %.1f\n", a, b, c, e, f, t.v, local, static_cast<int>(ints.size()), ints[3], dbls[1]);
    }
    std::printf("copies=%d dtors=%d\n", copies, dtors);
    return 0;
}
