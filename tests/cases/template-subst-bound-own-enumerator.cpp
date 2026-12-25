// [temp.dep.constexpr]/2: a data member's bound over the class's own enumerator, itself over the parameters - the plain name, named
// through the class or its enumeration, one after another, over sizeof(T), beside an ordinary `k` outside the class.
extern "C" int printf(const char *, ...);
enum { k = 3 };

template <int N> struct Ring {
    enum { cap = N, room = cap + 1 };
    enum Shape { Rows = N * 2, Cols };
    int items[cap];
    char spare[Ring::room];
    short grid[Ring<N>::Cols];
    char named[Shape::Rows];
    long long ordinary[k];
    int count;
    Ring() : count(0) { for (int i = 0; i < cap; i++) items[i] = i * N; }
    int total() const { int t = 0; for (int i = 0; i < Ring::cap; i++) t += items[i]; return t; }
    int sizes() const { return static_cast<int>(sizeof items + sizeof spare * 1000 + sizeof grid * 100000); }
    int last() const { return items[cap - 1]; }
};
template <class T> struct Words {
    enum { per = sizeof(T), many = 16 / per };
    T held[many];
    char raw[per > 2 ? per : 2];
    T sum() const { T t = T(); for (int i = 0; i < many; i++) t = t + held[i]; return t; }
    void fill(T v) { for (int i = 0; i < many; i++) held[i] = v; }
};

template <int N> void show() {
    Ring<N> r;
    printf("%d %d %d %d %d\n", r.total(), r.sizes(), r.last(), static_cast<int>(sizeof r.named), static_cast<int>(sizeof r.ordinary / sizeof r.ordinary[0]));
}
template <class T> void words(T v) {
    Words<T> w;
    w.fill(v);
    printf("%d %d %d\n", static_cast<int>(w.sum()), static_cast<int>(sizeof w.held / sizeof w.held[0]), static_cast<int>(sizeof w.raw));
}

int main() {
    show<2>();
    show<5>();
    words('\2');
    words(static_cast<short>(3));
    words(1.5);
    return 0;
}
