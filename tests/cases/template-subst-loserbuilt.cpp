// A dependent-name call of a member whose losing overload takes a class a converting constructor makes from the argument:
// the exact candidate wins and no temporary is made for the loser (Templates::rankedBest). Tag counts what it built.
#include <cstdio>

struct Tag {
    int v;
    static int made;
    Tag(int x);
    ~Tag();
};
int Tag::made = 0;
Tag::Tag(int x) : v(x + 100) { made++; }
Tag::~Tag() { made += 10; }

template <class T> struct Box {
    T v_;
    Box() : v_() {}
    int put(T x) { v_ = x; return 1; }
    int put(const Tag &t) { v_ = static_cast<T>(t.v); return 2; }
    int twice(T x) { return put(x) + put(x + 1); }
    int tagged(int x) { return put(Tag(x)); }
};

int main() {
    Box<int> b;
    int r = b.twice(5);
    std::printf("%d %d %d\n", r, b.v_, Tag::made);
    Box<long long> c;
    r = c.twice(7);
    std::printf("%d %d %d\n", r, static_cast<int>(c.v_), Tag::made);
    r = b.tagged(3);
    std::printf("%d %d %d\n", r, b.v_, Tag::made);
    return 0;
}
