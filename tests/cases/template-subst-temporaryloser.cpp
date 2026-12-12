#include <cstdio>

template <class C> struct Str {
    const C *s_;
    unsigned n_;
    Str(const C *s) : s_(s), n_(0) { while (s[n_]) n_++; }
    Str(const C *s, unsigned n) : s_(s), n_(n) {}
    Str(const Str &o) : s_(o.s_), n_(o.n_) {}
    Str(const Str &o, unsigned pos) : s_(o.s_ + pos), n_(o.n_ - pos) {}
    template <class It> Str(It a, It b) : s_(a), n_(b - a) {}
    ~Str() {}
    const C *p() const { return s_; }
    Str tail(unsigned pos) const { return Str(p() + pos, n_ - pos); }
    Str head(unsigned n) const { return Str(s_, n); }
};

int main() {
    Str<char> a("hello");
    Str<char> t = a.tail(2), h = a.head(3);
    std::printf("%u %c %u %c\n", t.n_, *t.s_, h.n_, h.s_[2]);
}
