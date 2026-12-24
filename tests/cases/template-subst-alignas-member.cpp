// `alignas(T)` on members of a class template beside others: each made class lays them at its own T's alignment.
extern "C" int printf(const char *, ...);

struct Wide { long long a; double b; };
struct Three { char c[3]; };

template <class T, class U> struct Two {
    char tag;
    alignas(T) char first[sizeof(T)];
    char mid;
    alignas(U) unsigned char second[sizeof(U) * 2], third[1];
    int place(const void *p) const { return static_cast<int>(static_cast<const char *>(p) - &tag); }
    int all() const { return place(first) * 10000 + place(second) * 100 + place(third); }
};
template <class T> struct Held {
    alignas(T) char room;
    char next;
    T value() const { return T(next); }
};
template <class T> struct From : Held<T> { short s; };

int main() {
    Two<int, char> a;
    Two<Wide, int> b;
    Two<Three, double> c;
    printf("%d %d %d\n", a.all(), static_cast<int>(sizeof a), static_cast<int>(alignof(Two<int, char>)));
    printf("%d %d %d\n", b.all(), static_cast<int>(sizeof b), static_cast<int>(alignof(Two<Wide, int>)));
    printf("%d %d %d\n", c.all(), static_cast<int>(sizeof c), static_cast<int>(alignof(Two<Three, double>)));
    Held<double> h;
    h.next = 7;
    From<int> f;
    f.next = 9;
    printf("%d %.1f %d %d\n", static_cast<int>(sizeof h), h.value(), static_cast<int>(sizeof f), f.value());
    return 0;
}
