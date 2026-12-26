// `reinterpret_cast<T *>(p)` in a template, T a class and p a pointer to another type: storage read as the object built in it, an
// object read as bytes, a base's pointer that keeps its address where a static_cast steps, and a const one.
#include <new>
extern "C" int printf(const char *, ...);

struct Left { int l; };
struct Right { int r; };
struct Both : Left, Right { int b; };
struct Pair { short a, b; };

template <class T> struct Slot {
    long long store[(sizeof(T) + 7) / 8];
    unsigned char *raw() { return reinterpret_cast<unsigned char *>(store); }
    T *at() { return reinterpret_cast<T *>(raw()); }
    const T *at() const { const long long *p = store; return reinterpret_cast<const T *>(p); }
    void put(const T &v) { new (store) T(v); }
};

template <class T> int bytes(const T *p, int n) { const unsigned char *b = reinterpret_cast<const unsigned char *>(p); int s = 0; for (int i = 0; i < n; i++) s += b[i]; return s; }
template <class To, class From> To *as(From *p) { return reinterpret_cast<To *>(p); }
template <class To, class From> To *step(From *p) { return static_cast<To *>(p); }

int main() {
    Slot<Pair> s;
    Pair p = {3, 4};
    s.put(p);
    s.at()->b += 5;
    const Slot<Pair> &c = s;
    printf("%d %d %d\n", s.at()->a, c.at()->b, bytes(s.at(), (int)sizeof(Pair)));
    Slot<int> i;
    i.put(258);
    printf("%d %d\n", *i.at(), bytes(i.at(), (int)sizeof(int)));
    Both both;
    both.l = 1, both.r = 2, both.b = 3;
    Right *r = &both;
    printf("%d %d %d\n", as<char>(as<Both>(r)) == as<char>(r), step<Both>(r) == &both, step<Both>(r)->b);
    printf("%d\n", as<const Left>(&both)->l);
    return 0;
}
