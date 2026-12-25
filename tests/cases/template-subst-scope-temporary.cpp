// cx-m87aq: `typename Tag<It>::type(t)`, a scope's public nested class called by its qualified name, is a temporary of the class
// the binding makes, its constructor chosen over the bound arguments; a private one, or no constructor, stays the replay's to refuse.
extern "C" int printf(const char *, ...);
template <class T> struct Tag {
    struct type {
        int k;
        type() : k(1) {}
        type(int x) : k(x) {}
        type(T *p, int x) : k(p != 0 ? x * 2 : 0) {}
        int twice() const { return k * 2; }
    };
};
template <class It> int kOf(It t) { return typename Tag<It>::type(t).k; }
template <class It> int none(It) { return (typename Tag<It>::type()).k; }
template <class It> int two(It t) { return typename Tag<It>::type(&t, 4).twice(); }
template <class T> struct Uses {
    int get(int x) const { return typename Tag<T>::type(x).twice(); }
};
int main() {
    printf("%d %d %d\n", kOf(9), kOf('a'), none(0));
    printf("%d %d\n", two(1), two(2.5));
    Uses<double> u;
    printf("%d\n", u.get(5));
    return 0;
}
