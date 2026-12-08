// R5 (m8r5k5): a dependent-name member call over a member access's element - `push(o.items_[i])`, `push(p->at_[i])`, as
// vector's copyFrom - made from the read, the element an lvalue of the bound type ([expr.sub]/1) over an array and a pointer.
extern "C" int printf(const char *, ...);

template <class T> struct Box {
    T items_[8];
    T *at_;
    int n_;
    Box();
    void push(const T &v) { items_[n_] = v; n_++; }
    void push(T &&v) { items_[n_] = v + v; n_++; }
    void copyFrom(const Box &o) { for (int i = 0; i < o.n_; i++) push(o.items_[i]); }
    void addFrom(const Box *p) { for (int i = 0; i < p->n_; i++) push(p->at_[i]); }
    T sum() const { T s = items_[0]; for (int i = 1; i < n_; i++) s += items_[i]; return s; }
};
template <class T> Box<T>::Box() : at_(items_), n_(0) {}

int main() {
    Box<int> a, b;
    a.push(3);
    a.push(4);
    b.copyFrom(a);
    b.addFrom(&a);
    printf("%d %d\n", b.n_, b.sum());
    Box<double> c, d;
    c.push(1.5);
    d.copyFrom(c);
    d.addFrom(&c);
    printf("%d %.1f\n", d.n_, d.sum());
    return 0;
}
