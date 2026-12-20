#include <cstdio>
static int ctor, copy, move_, asg, masg, dtor;
struct Id {
    int n;
    Id() : n(0) { ctor++; }
    explicit Id(int k) : n(k) { ctor++; }
    Id(const Id &o) : n(o.n) { copy++; }
    Id(Id &&o) : n(o.n) { move_++; }
    Id &operator=(const Id &o) { n = o.n; asg++; return *this; }
    Id &operator=(Id &&o) { n = o.n; masg++; return *this; }
    ~Id() { dtor++; }
};
template <class T> struct Slot {
    Id id_; T held_;
    void set(const T &v, int n) { held_ = v; id_ = Id(n); }
    void clear() { id_ = Id(); }
};
int main() {
    { Slot<int> a; a.set(4, 9); Slot<char> b; b.set('x', 2); b.clear(); std::printf("%d %d\n", a.id_.n, b.id_.n); }
    std::printf("c%d cp%d mv%d as%d mas%d d%d\n", ctor, copy, move_, asg, masg, dtor);
    return 0;
}
