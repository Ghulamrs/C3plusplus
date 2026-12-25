// `iterator(items_)`, items_ an array of a class: a temporary of a member type whose argument decays to a pointer
// ([conv.array]/1); in a const member function the elements are const.
#include <cstdio>

struct Coin {
    int cents;
    Coin() : cents(0) {}
    explicit Coin(int c) : cents(c) {}
};

template <class T, int N>
class Purse {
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
        bool operator!=(const iterator &o) const { return p_ != o.p_; }
    };
    class const_iterator {
        const T *p_;

    public:
        explicit const_iterator(const T *p) : p_(p) {}
        const T &operator*() const { return *p_; }
        const_iterator &operator++() {
            ++p_;
            return *this;
        }
        bool operator!=(const const_iterator &o) const { return p_ != o.p_; }
    };
    struct where {
        bool known;
        where(const void *p) : known(p != 0) {}
    };

    Purse() : n_(0) {}
    void add(const T &x) { items_[n_++] = x; }
    iterator begin() { return iterator(items_); }
    iterator end() { return iterator(items_ + n_); }
    const_iterator begin() const { return const_iterator(items_); }
    const_iterator end() const { return const_iterator(items_ + n_); }
    int kept() const { return where(items_).known ? n_ : 0; }
};

static int value(int v) { return v; }
static int value(const Coin &c) { return c.cents; }

template <class P>
int total(const P &p) {
    int sum = 0;
    for (typename P::const_iterator i = p.begin(); i != p.end(); ++i)
        sum += value(*i);
    return sum;
}

int main() {
    Purse<Coin, 4> coins;
    for (int i = 1; i <= 3; ++i)
        coins.add(Coin(i * 5));
    for (Purse<Coin, 4>::iterator i = coins.begin(); i != coins.end(); ++i)
        (*i).cents += 1;
    Purse<int, 3> plain;
    plain.add(7);
    plain.add(8);
    for (Purse<int, 3>::iterator i = plain.begin(); i != plain.end(); ++i)
        *i *= 2;
    std::printf("%d in %d, %d in %d\n", total(coins), coins.kept(), total(plain), plain.kept());
    return 0;
}
