// R5 (m8r5e38): `value_type(k, V())` as map's operator[] writes it - `const B &` binds the scalar prvalue V() by its temporary.
// (<map> and <unordered_map> themselves leave one library body the read does not parse under -templates=subst.)
#include <cstdio>

template <class A, class B> struct Two {
    A first;
    B second;
    Two(const A &a, const B &b) : first(a), second(b) {}
};

template <class K, class V> struct Table {
    typedef Two<const K, V> value_type;
    V last;
    V put(const K &k) {
        value_type made(value_type(k, V()));
        last = made.second;
        return made.second + static_cast<V>(made.first);
    }
};

int main() {
    Table<int, int> t;
    Table<char, double> d;
    const int tp = t.put(4);
    const double dp = d.put('A');
    std::printf("%d %d %.1f\n", tp, t.last, dp);
    return 0;
}
