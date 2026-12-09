// R5: <vector>'s `operator==` and `operator<` - `a[i]` of a class the read named over its parameter (`const vector<T> &`),
// its const operator[] chosen beside the non-const one, the element an lvalue compared and read.
#include <cstdio>
#include <vector>

template <class T> class Seq {
public:
    Seq(T a, T b, T c);
    unsigned size() const;
    T &operator[](unsigned i);
    const T &operator[](unsigned i) const;
private:
    T v_[3];
};
template <class T> Seq<T>::Seq(T a, T b, T c) { v_[0] = a; v_[1] = b; v_[2] = c; }
template <class T> unsigned Seq<T>::size() const { return 3; }
template <class T> T &Seq<T>::operator[](unsigned i) { return v_[i]; }
template <class T> const T &Seq<T>::operator[](unsigned i) const { return v_[i]; }

template <class T> bool same(const Seq<T> &a, const Seq<T> &b) {
    for (unsigned i = 0; i < a.size(); i++) if (!(a[i] == b[i])) return false;
    return true;
}
template <class T> T sum(const Seq<T> &a) {
    T s = 0;
    for (unsigned i = 0; i < a.size(); i++) s += a[i];
    return s;
}

int main() {
    Seq<int> a(1, 2, 3), b(1, 2, 3), c(1, 5, 3);
    Seq<double> d(0.5, 1.5, 2.0);
    printf("%d %d %d %g\n", same(a, b), same(a, c), sum(a), sum(d));
    std::vector<int> v, w;
    v.push_back(4); v.push_back(7);
    w.push_back(4); w.push_back(8);
    std::vector<double> x(2, 1.25), y(2, 1.25);
    printf("%d %d %d %d %d\n", v == w, v < w, w < v, x == y, x < y);
    return 0;
}
