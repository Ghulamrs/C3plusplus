// A partial specialization written `class` is a class: its key in a Microsoft name is V, as its primary's is.
#include <cstdio>
template <class S> class F { };
template <class R, class... A> class F<R(A...)> {
public:
    int n;
    void swap(F &o) { int t = n; n = o.n; o.n = t; }
};
template <class T> class G { public: int n; };
template <class T> class G<T *> { public: int n; };
template <class T> struct H { int n; };
template <class T> struct H<T *> { int n; };
int twice(G<int> &g) { return g.n * 2; }
int twice(G<int *> &g) { return g.n * 2; }
int twice(H<int *> &h) { return h.n * 2; }
int main() {
    F<int(int)> f, g; f.n = 1; g.n = 2; f.swap(g);
    G<int> a; a.n = 2;
    G<int *> c; c.n = 3;
    H<int *> h; h.n = 4;
    std::printf("%d %d %d %d\n", f.n, twice(a), twice(c), twice(h));
    return 0;
}
