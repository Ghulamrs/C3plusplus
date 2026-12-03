// R5-c step 21: a function object called by name - a data member and a local whose class is the binding's - its operator()
// on that object, laid after a member whose size is the binding's.
#include <stdio.h>

struct Hash {
    int salt;
    int operator()(int k) const;
};
int Hash::operator()(int k) const { return k * 31 + salt; }

struct Counter {
    int calls;
    int operator()(int k);
};
int Counter::operator()(int k) { calls++; return k + calls; }

struct Less {
    bool operator()(int a, int b) const;
};
bool Less::operator()(int a, int b) const { return a < b; }

template <class H, class T> struct Table {
    T tag_[3];
    H h_;
    int find(int k) const { return h_(k) + 1; }
    int bump(int k) { return h_(k) * 2; }
};

template <class C> int before(int a, int b) {
    C less;
    return less(a, b) ? 1 : 0;
}

int main() {
    Table<Hash, char> t;
    t.tag_[0] = 'x';
    t.h_.salt = 5;
    Table<Counter, long long> u;
    u.h_.calls = 0;
    printf("%d %c\n", t.find(2), t.tag_[0]);
    printf("%d\n", u.bump(10));
    printf("%d\n", u.bump(10));
    printf("%d %d\n", before<Less>(1, 2), before<Less>(3, 2));
    return 0;
}
