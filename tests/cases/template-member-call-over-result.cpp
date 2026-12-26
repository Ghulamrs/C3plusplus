// A member function called on a member function's result, with another's result for its argument, each a class with a destructor:
// `part(p, n).compare(o.part(q, m))`, as std::basic_string's five-argument compare is written; and that compare.
#include <string>
#include "lifetime.h"

template <class T> class Seq {
    T *at_;
    int n_;
public:
    Seq(const T *p, int n) : at_(new T[n]), n_(n) { lfBuilt(this, "Seq"); for (int i = 0; i < n; i++) at_[i] = p[i]; }
    Seq(const Seq &o) : at_(new T[o.n_]), n_(o.n_) { lfBuilt(this, "Seq"); for (int i = 0; i < n_; i++) at_[i] = o.at_[i]; }
    ~Seq() { lfGone(this, "Seq"); delete[] at_; }
    Seq part(int from, int n) const { return Seq(at_ + from, n); }
    int compare(const Seq &o) const {
        for (int i = 0; i < n_ && i < o.n_; i++) if (at_[i] != o.at_[i]) return at_[i] < o.at_[i] ? -1 : 1;
        return n_ < o.n_ ? -1 : n_ > o.n_;
    }
    int compare(int from, int n, const Seq &o, int from2, int n2) const { return part(from, n).compare(o.part(from2, n2)); }
    bool heads(const Seq &o, int n) const { if (part(0, n).compare(o.part(0, n)) != 0) return false; return n_ >= n; }
    int copied(Seq o) const { return compare(o); }
    int whole(const Seq &o) const { return copied(o.part(0, o.n_)); }
};

int main() {
    {
        int a[] = {1, 2, 3, 4}, b[] = {9, 2, 3, 5};
        double c[] = {0.5, 1.5}, d[] = {1.5, 0.5};
        Seq<int> s(a, 4), t(b, 4);
        Seq<double> u(c, 2), v(d, 2);
        printf("%d %d %d\n", s.compare(1, 2, t, 1, 2), s.compare(1, 3, t, 1, 3), t.compare(0, 1, s, 0, 1));
        printf("%d %d\n", u.compare(0, 1, v, 1, 1), u.compare(1, 1, v, 0, 2));
        printf("%d %d %d\n", s.heads(t, 2), s.heads(s, 2), s.whole(t));
    }
    std::string a("hello world"), b("a world apart");
    printf("%d %d %d\n", a.compare(6, 5, b, 2, 5), a.compare(0, 5, b, 0, 1) > 0, b.compare(0, 1, a, 0, 5) < 0);
    lfReport();
    return 0;
}
