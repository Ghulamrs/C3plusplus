// A fixed-capacity bag with an iterator class, and algorithms that compare and add what the iterator gives.
#include <cstdio>

template <class T, int N>
class Bag {
    T items_[N];
    int n_;

public:
    class iterator {
        T *p_;

    public:
        explicit iterator(T *p) : p_(p) {}
        T &operator*() const { return *p_; }
        iterator &operator++() {
            ++p_;
            return *this;
        }
        bool operator==(const iterator &o) const { return p_ == o.p_; }
        bool operator!=(const iterator &o) const { return p_ != o.p_; }
    };

    Bag() : n_(0) {}
    bool add(const T &x) {
        if (n_ == N)
            return false;
        items_[n_] = x;
        ++n_;
        return true;
    }
    iterator begin() { return iterator(items_); }
    iterator end() { return iterator(items_ + n_); }
};

struct Money {
    int units, cents;
    Money() : units(0), cents(0) {}
    Money(int u, int c) : units(u), cents(c) {}
    bool operator==(const Money &o) const { return units == o.units && cents == o.cents; }
};

bool operator<(const Money &a, const Money &b) { return a.units < b.units || (a.units == b.units && a.cents < b.cents); }

template <class It, class V>
It find(It a, It b, const V &v) {
    while (a != b) {
        if (*a == v)
            return a;
        ++a;
    }
    return b;
}

template <class It, class V>
int count(It a, It b, const V &v) {
    int n = 0;
    for (; a != b; ++a)
        if (*a == v)
            ++n;
    return n;
}

template <class It, class V>
int below(It a, It b, const V &limit) {
    int n = 0;
    for (; a != b; ++a)
        if (*a < limit)
            ++n;
    return n;
}

template <class It>
bool sorted(It a, It b) {
    if (a == b)
        return true;
    It next = a;
    ++next;
    for (; next != b; ++a, ++next)
        if (*next < *a)
            return false;
    return true;
}

template <class It, class V>
V sum(It a, It b, V s) {
    for (; a != b; ++a)
        s = s + *a;
    return s;
}

template <class It>
bool same(It a, It b, It c) {
    for (; a != b; ++a, ++c)
        if (!(*a == *c))
            return false;
    return true;
}

int main() {
    Bag<int, 8> b;
    for (int i = 0; i < 8; ++i)
        b.add(i * 3 % 5);
    std::printf("overflow refused: %d\n", b.add(99) ? 0 : 1);
    for (Bag<int, 8>::iterator i = b.begin(); i != b.end(); ++i)
        std::printf("%d ", *i);
    std::printf("\n");
    std::printf("threes: %d, below 2: %d, sum: %d\n", count(b.begin(), b.end(), 3), below(b.begin(), b.end(), 2), sum(b.begin(), b.end(), 100));
    std::printf("sorted: %d, same as itself: %d\n", sorted(b.begin(), b.end()) ? 1 : 0, same(b.begin(), b.end(), b.begin()) ? 1 : 0);
    std::printf("first 4 is %s\n", find(b.begin(), b.end(), 4) == b.end() ? "missing" : "there");
    std::printf("first 7 is %s\n", find(b.begin(), b.end(), 7) == b.end() ? "missing" : "there");

    Bag<Money, 4> m;
    m.add(Money(1, 50));
    m.add(Money(2, 5));
    m.add(Money(2, 5));
    m.add(Money(7, 0));
    std::printf("2.05 twice: %d, below 2.05: %d\n", count(m.begin(), m.end(), Money(2, 5)), below(m.begin(), m.end(), Money(2, 5)));
    std::printf("sorted: %d, same as itself: %d\n", sorted(m.begin(), m.end()) ? 1 : 0, same(m.begin(), m.end(), m.begin()) ? 1 : 0);
    Bag<Money, 4>::iterator at = find(m.begin(), m.end(), Money(7, 0));
    (*at).cents = 99;
    std::printf("%d.%02d, 7.00 now %s\n", (*at).units, (*at).cents, find(m.begin(), m.end(), Money(7, 0)) == m.end() ? "missing" : "there");
    return 0;
}
