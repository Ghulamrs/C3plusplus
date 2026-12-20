#include <cstdio>
#include <vector>
static int eqs, ceqs;
struct Key {
    int a;
    bool operator==(const Key &o) const { ceqs++; return a == o.a; }
    bool operator==(const Key &o) { eqs++; return a == o.a; }
    bool operator!=(const Key &o) const { return a != o.a; }
    Key operator+(const Key &o) const { Key r = { a + o.a }; return r; }
    Key &operator+=(const Key &o) { a += o.a; return *this; }
    bool operator!() const { return a == 0; }
};
bool operator<(const Key &x, int y) { return x.a < y; }
bool operator<(int x, const Key &y) { return x < y.a; }
template <class T> struct Arr {
    T d[4];
    T &operator[](int i) { return d[i]; }
    const T &operator[](int i) const { return d[i]; }
};
template <class C> int cmp(C &a, const C &b, int n) {
    int r = 0;
    for (int i = 0; i < n; i++) {
        if (a[i] == b[i]) r += 1;
        if (b[i] == a[i]) r += 10;
        if (a[i] != b[i]) r += 100;
        if (a[i] < 2) r += 1000;
        if (2 < b[i]) r += 10000;
        if (a[i] == a[n - 1 - i]) r += 100000;
        if (!b[i]) r += 1000000;
    }
    return r;
}
template <class C> int arith(C &a, const C &b) {
    a[0] += b[1];
    a[1] = a[0] + b[2];
    a[2] = b[0] + b[3] + a[1];
    return a[0].a * 10000 + a[1].a * 100 + a[2].a;
}
int main() {
    Arr<Key> a, b;
    for (int i = 0; i < 4; i++) { a[i].a = i; b[i].a = i == 2 ? 9 : i; }
    int r = cmp(a, b, 4);
    std::vector<Key> v(4), w(4);
    for (int i = 0; i < 4; i++) { v[i].a = i; w[i].a = 3 - i; }
    int r2 = cmp(v, w, 4);
    std::printf("%d %d e%d c%d %d %d\n", r, r2, eqs, ceqs, arith(a, b), arith(v, w));
    return 0;
}
