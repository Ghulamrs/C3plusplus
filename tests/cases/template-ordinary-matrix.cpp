// A small matrix over any number type, with operator*, operator+ and operator==, used with int and with a fraction class.
#include <cstdio>

class Frac {
    int n_, d_;
    static int gcd(int a, int b) {
        while (b != 0) {
            int t = a % b;
            a = b;
            b = t;
        }
        return a < 0 ? -a : a;
    }

public:
    Frac() : n_(0), d_(1) {}
    Frac(int n) : n_(n), d_(1) {}
    Frac(int n, int d) : n_(n), d_(d) {
        int g = gcd(n_, d_);
        if (g > 1) {
            n_ /= g;
            d_ /= g;
        }
    }
    Frac operator+(const Frac &o) const { return Frac(n_ * o.d_ + o.n_ * d_, d_ * o.d_); }
    Frac operator*(const Frac &o) const { return Frac(n_ * o.n_, d_ * o.d_); }
    bool operator==(const Frac &o) const { return n_ == o.n_ && d_ == o.d_; }
    bool operator!=(const Frac &o) const { return !(*this == o); }
    int num() const { return n_; }
    int den() const { return d_; }
};

template <class T, int R, int C>
class Matrix {
    T m_[R][C];

public:
    Matrix() {
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < C; ++j)
                m_[i][j] = T();
    }
    T &operator()(int i, int j) { return m_[i][j]; }
    const T &operator()(int i, int j) const { return m_[i][j]; }
    int rows() const { return R; }
    int cols() const { return C; }
    Matrix operator+(const Matrix &o) const {
        Matrix r;
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < C; ++j)
                r.m_[i][j] = m_[i][j] + o.m_[i][j];
        return r;
    }
    Matrix &operator+=(const Matrix &o) {
        *this = *this + o;
        return *this;
    }
    bool operator==(const Matrix &o) const {
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < C; ++j)
                if (m_[i][j] != o.m_[i][j])
                    return false;
        return true;
    }
    Matrix<T, C, R> transposed() const {
        Matrix<T, C, R> t;
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < C; ++j)
                t(j, i) = m_[i][j];
        return t;
    }
};

template <class T, int R, int K, int C>
Matrix<T, R, C> operator*(const Matrix<T, R, K> &a, const Matrix<T, K, C> &b) {
    Matrix<T, R, C> r;
    for (int i = 0; i < R; ++i)
        for (int j = 0; j < C; ++j) {
            T s = T();
            for (int k = 0; k < K; ++k)
                s = s + a(i, k) * b(k, j);
            r(i, j) = s;
        }
    return r;
}

template <class T, int N>
Matrix<T, N, N> identity() {
    Matrix<T, N, N> r;
    for (int i = 0; i < N; ++i)
        r(i, i) = T(1);
    return r;
}

template <class T, int N>
T trace(const Matrix<T, N, N> &m) {
    T s = T();
    for (int i = 0; i < N; ++i)
        s = s + m(i, i);
    return s;
}

void show(int v) { std::printf("%4d", v); }
void show(const Frac &f) { std::printf(" %d/%d", f.num(), f.den()); }

template <class T, int R, int C>
void print(const char *name, const Matrix<T, R, C> &m) {
    std::printf("%s (%dx%d)\n", name, m.rows(), m.cols());
    for (int i = 0; i < R; ++i) {
        for (int j = 0; j < C; ++j)
            show(m(i, j));
        std::printf("\n");
    }
}

int main() {
    Matrix<int, 2, 3> a;
    Matrix<int, 3, 2> b;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 3; ++j) {
            a(i, j) = i * 3 + j + 1;
            b(j, i) = (i + 1) * (j - 1);
        }
    print("a", a);
    print("b", b);
    Matrix<int, 2, 2> ab = a * b;
    print("a*b", ab);
    Matrix<int, 3, 3> ba = b * a;
    print("b*a", ba);
    std::printf("trace %d and %d\n", trace(ab), trace(ba));
    std::printf("a*I == a: %d\n", a * identity<int, 3>() == a ? 1 : 0);
    std::printf("transpose twice: %d\n", a.transposed().transposed() == a ? 1 : 0);
    Matrix<int, 2, 2> twice = ab + ab;
    ab += ab;
    std::printf("sum equal: %d, changed: %d\n", twice == ab ? 1 : 0, ab == a * b ? 0 : 1);

    Matrix<Frac, 2, 2> h;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            h(i, j) = Frac(1, i + j + 1);
    print("h", h);
    print("h*h", h * h);
    print("h+h", h + h);
    Frac t = trace(h * identity<Frac, 2>());
    std::printf("trace %d/%d\n", t.num(), t.den());
    return 0;
}
