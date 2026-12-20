#include <cstdio>
struct Big { int v; Big(int x = 0) : v(x) {} };
bool operator==(const Big &a, const Big &b) { return a.v == b.v; }
bool operator<(const Big &a, const Big &b) { return a.v < b.v; }
int byval = 0;
template <class T> class Row {
public:
    explicit Row(int n) : n_(n) { for (int i = 0; i < 8; i++) v_[i] = T(); }
    int size() const { return n_; }
    T &operator[](int i) { return v_[i]; }
    const T &operator[](int i) const { return v_[i]; }
    T operator[](long i) const { byval++; return v_[i]; }
    T *operator[](const char *s) { return v_ + (s[0] - '0'); }
private:
    int n_;
    T v_[8];
};
template <class T> bool operator==(const Row<T> &a, const Row<T> &b) {
    for (int i = 0; i < a.size(); i++) if (!(a[i] == b[i])) return false;
    return true;
}
template <class T> bool operator<(const Row<T> &a, const Row<T> &b) {
    for (long i = 0; i < a.size(); i++) { if (a[i] < b[i]) return true; if (b[i] < a[i]) return false; }
    return false;
}
template <class T> int mixed(Row<T> &a, const Row<T> &b) { return (a[0] != b[1]) + (a[1L] >= b[1]) * 2 + (*a["2"] == b[2]) * 4 + (a[3] + b[3] > a[3] * b[3]) * 8 + ((a[1] = b[2]) == b[2]) * 16; }
int main() {
    Row<int> a(3), b(3); Row<double> x(2), y(2); Row<Big> p(2), q(2); Row<char> c(2), d(2); Row<unsigned> u(1), w(1); Row<const char *> s(1), t(1);
    a[2] = 7; x[1] = 0.5; q[1] = Big(4); c[0] = 'x'; u[0] = 4000000000u; w[0] = 1; s[0] = "k"; t[0] = s[0];
    printf("%d %d %d %d %d %d %d %d\n", a == b, a < b, b < a, x < y, y < x, p == q, p < q, q < p);
    printf("%d %d %d %d %d %d\n", c == d, d < c, u < w, w < u, s == t, byval);
    a[1] = 1; a[3] = 2; b[3] = 2;
    printf("%d %d\n", mixed(a, b), mixed(x, y));
    return 0;
}
