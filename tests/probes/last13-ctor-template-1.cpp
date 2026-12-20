#include <cstdio>
static int ctor, copy, dtor;
struct Tag { int n_; Tag() : n_(3) { ctor++; } Tag(const Tag &o) : n_(o.n_) { copy++; } ~Tag() { dtor++; } };
struct Five { int get() const { return 5; } };
struct Six { Tag t; int get() const { return 6 + t.n_; } };
template <class T> int twice(const T &t) { return 2 * t.get(); }
struct Meter {
    int v_; Tag t_;
    template <class T> explicit Meter(const T &t) : v_(twice(t)), t_() { v_ += t_.n_; }
    template <class T, class U> Meter(const T &t, U u) : v_(twice(t) + (int)u), t_(Tag()) {}
    template <class T> int more(const T &t) { Tag local; return v_ + twice(t) + local.n_; }
};
int main() {
    { Meter m((Five())); Six s; Meter n(s, 2.9); Meter o(s, 'a');
      std::printf("%d %d %d %d %d\n", m.v_, n.v_, o.v_, m.more(Five()), n.more(s)); }
    std::printf("c%d cp%d d%d\n", ctor, copy, dtor);
    return 0;
}
