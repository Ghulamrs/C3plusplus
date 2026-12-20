// `return d_;` by value, d_ a data member of a class copied by its bytes, as chrono's time_since_epoch returns its duration.
#include <chrono>
#include <cstdio>

template <class T> struct Pt { T x, y; };
template <class T> struct Wide { T a[5]; };
template <class T> struct Box {
    Pt<T> p_;
    Wide<T> w_;
    const Pt<T> &r_;
    Box(T x, T y, const Pt<T> &r) : r_(r) { p_.x = x, p_.y = y; for (int i = 0; i < 5; i++) w_.a[i] = x * i; }
    Pt<T> where() const { return p_; }
    Wide<T> wide() const { return w_; }
    Pt<T> other() const { return r_; }
    Pt<T> moved(T d) const { Pt<T> q = p_; q.x += d; return q; }
};

int main() {
    Pt<int> o = { 7, 8 };
    Pt<double> e = { 0.5, 0.25 };
    Box<int> b(3, 4, o);
    Box<double> c(1.5, 2.5, e);
    Pt<int> w = b.where();
    Pt<double> v = c.where();
    std::chrono::steady_clock::time_point t;
    std::printf("%d %d %g %g %d %d %g\n", w.x, w.y, v.x, v.y, b.moved(2).x, b.wide().a[4], c.wide().a[2]);
    std::printf("%d %g %lld\n", b.other().y, c.other().x, static_cast<long long>(t.time_since_epoch().count()));
    return 0;
}
