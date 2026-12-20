// A member call on a call's class temporary over a class reference, `substr(pos, n).compare(o)`.
#include <cstdio>
#include <string>

template <class C> struct Word {
    C c_[8];
    int n_;
    explicit Word(const C *s) : n_(0) { while (s[n_] != 0 && n_ < 7) { c_[n_] = s[n_]; n_++; } c_[n_] = 0; }
    Word(const Word &o) : n_(o.n_) { for (int i = 0; i <= n_; i++) c_[i] = o.c_[i]; }
    ~Word() { n_ = -1; }
    Word part(int pos, int n) const { Word w(c_ + pos); if (n < w.n_) w.n_ = n, w.c_[n] = 0; return w; }
    int same(const Word &o) const {
        if (n_ != o.n_) return n_ < o.n_ ? -1 : 1;
        for (int i = 0; i < n_; i++) if (c_[i] != o.c_[i]) return c_[i] < o.c_[i] ? -1 : 1;
        return 0;
    }
    int same(int pos, int n, const Word &o) const { return part(pos, n).same(o); }
    int same(int pos, int n, const Word &o, int pos2, int n2) const { return part(pos, n).same(o.part(pos2, n2)); }
};

int main() {
    Word<char> a("abcdef"), b("cde"), c("xcdy");
    std::string s("hello world"), t("world"), u("say hello");
    std::printf("%d %d %d %d\n", a.same(2, 3, b), a.same(0, 3, b), a.same(2, 2, c, 1, 2), a.same(1, 2, c, 0, 2));
    std::printf("%d %d %d\n", s.compare(6, 5, t), s.compare(0, 5, u, 4, 5), s.compare(0, 4, t) < 0);
    return 0;
}
