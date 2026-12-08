// R5 (m8r5e38): `value_type(k, V())` in operator[] - pair's `T2 &&` binds the scalar prvalue V() by its temporary.
#include <cstdio>
#include <map>
#include <unordered_map>

template <class A, class B> struct Two {
    A first;
    B second;
    Two(const A &a, const B &b) : first(a), second(b) {}
};

template <class K, class V> struct Table {
    typedef Two<const K, V> value_type;
    V last;
    V put(const K &k) {
        const value_type made = value_type(k, V());
        last = made.second;
        return made.second + static_cast<V>(made.first);
    }
};

int main() {
    std::map<int, int> m;
    m[3] = 7;
    m[5] += 2;
    const int m9 = m[9];
    std::printf("%d %d %d %d\n", m[3], m[5], m9, static_cast<int>(m.size()));
    std::unordered_map<int, double> u;
    u[1] = 1.5;
    u[2] += 0.25;
    const double u4 = u[4];
    std::printf("%.2f %.2f %.2f %d\n", u[1], u[2], u4, static_cast<int>(u.size()));
    Table<int, int> t;
    Table<char, double> d;
    const int tp = t.put(4);
    const double dp = d.put('A');
    std::printf("%d %d %.1f\n", tp, t.last, dp);
    return 0;
}
