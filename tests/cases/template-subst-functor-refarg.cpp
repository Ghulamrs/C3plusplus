// R5-c step 22: a function object called by name over a reference parameter - `h_(k)` for `const K &k` and `K &k` - its
// operator() over a scalar, on that object.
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

template <class H, class K> struct Table {
    H h_;
    K last_;
    unsigned find(const K &k) const { return h_(k) % 7u; }
    int bump(K &k) { k = k + 1; last_ = k; return h_(k) * 2; }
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
    return 0;
}
