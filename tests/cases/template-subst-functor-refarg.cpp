// R5-c step 22: a function object called by name over a reference parameter - `h_(k)` for `const K &k` and `K &k` - and
// over a static member of a bound class, `h_(G::get(k))`, as <__hash_table>'s linkNew calls it.
#include <stdio.h>

struct Hash {
    unsigned salt;
    unsigned operator()(unsigned k) const;
};
unsigned Hash::operator()(unsigned k) const { return k * 31u + salt; }

struct Count {
    int calls;
    int operator()(long long k);
};
int Count::operator()(long long k) { calls++; return static_cast<int>(k) + calls; }

struct Twice {
    static const unsigned &get(const unsigned &k);
};
const unsigned &Twice::get(const unsigned &k) { return k; }

template <class H, class K> struct Table {
    H h_;
    K last_;
    unsigned find(const K &k) const { return h_(k) % 7u; }
    int bump(K &k) { k = k + 1; last_ = k; return h_(k) * 2; }
};

template <class H, class G> struct Keyed {
    H h_;
    unsigned slot(const unsigned &k) const { return h_(G::get(k)) % 5u; }
};

int main() {
    Table<Hash, unsigned> t;
    t.h_.salt = 5;
    unsigned a = 2;
    printf("%u %u\n", t.find(a), t.find(10u));
    Table<Count, long long> u;
    u.h_.calls = 0;
    long long b = 10;
    printf("%d\n", u.bump(b));
    const int c = u.bump(b);
    printf("%d %lld\n", c, u.last_);
    Keyed<Hash, Twice> w;
    w.h_.salt = 1;
    printf("%u\n", w.slot(3u));
    return 0;
}
