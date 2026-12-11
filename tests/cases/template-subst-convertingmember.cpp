// R5: a converting constructor template of a class template, its body made from the read under the class's binding and its own;
// `o.n_` names a member of another specialization of the class, made at need.
#include <cstdio>

template <class V, class R, class P> struct It {
    V *n_;
    int i_;
    It() : n_(0), i_(3) {}
    template <class R2, class P2> It(const It<V, R2, P2> &o) : n_(o.n_), i_(o.i_ + 1) {}
};

int main() {
    It<int, int &, int *> a;
    It<int, const int &, const int *> b(a);
    It<int, const int &, const int *> c(b);
    std::printf("%d %d %d\n", b.i_, c.i_, b.n_ == 0);
    return 0;
}
