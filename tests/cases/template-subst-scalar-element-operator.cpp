// `a[i] == b[i]` and `a[i] < b[i]` where a and b are a class the read named over its parameter and operator[] gives a
// scalar: built-in operators over the elements, so the comparisons are made from the read.
#include <stdio.h>

template <class T> class Row {
public:
    explicit Row(int n) : n_(n) { for (int i = 0; i < n; i++) v_[i] = T(); }
    int size() const { return n_; }
    T &operator[](int i) { return v_[i]; }
    const T &operator[](int i) const { return v_[i]; }

private:
    int n_;
    T v_[8];
};

template <class T> bool operator==(const Row<T> &a, const Row<T> &b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); i++)
        if (!(a[i] == b[i])) return false;
    return true;
}

template <class T> bool operator<(const Row<T> &a, const Row<T> &b) {
    for (int i = 0; i < a.size() && i < b.size(); i++) {
        if (a[i] < b[i]) return true;
        if (b[i] < a[i]) return false;
    }
    return a.size() < b.size();
}

int main() {
    Row<int> a(3), b(3), c(3);
    Row<double> x(2), y(2);
    for (int i = 0; i < 3; i++) a[i] = b[i] = c[i] = i;
    c[2] = 7;
    x[1] = 0.5;
    printf("%d %d %d %d %d %d\n", a == b, a == c, a < c, c < a, x < y, y < x);
    return 0;
}
