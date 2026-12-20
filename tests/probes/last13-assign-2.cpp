#include <cstdio>
static int asg, masg;
struct Id {
    int n;
    Id() : n(0) {}
    Id(int k, int j = 3) : n(k + j) {}
    Id &operator=(const Id &o) { n = o.n; asg++; return *this; }
};
struct Wide { long n; Wide() : n(0) {} Wide(double d) : n((long)d) {} Wide(long k) : n(k + 100) {} };
template <class T> struct Slot {
    Id id_; Wide w_; T held_;
    void set(const T &v, int n) { held_ = v; id_ = Id(n); w_ = Wide(5L); w_ = Wide(2.5); id_ = Id(n, n); }
};
int main() {
    Slot<int> a; a.set(4, 9);
    std::printf("%d %ld as%d\n", a.id_.n, a.w_.n, asg);
    return 0;
}
