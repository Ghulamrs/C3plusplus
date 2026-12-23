// A nested class's members defined outside its class template under -templates=subst, made from the read of the definition, each
// the member of its own nested class: two nested classes and the class around them have a `get` and a constructor apart, a name is
// the innermost class's, and a parameter written `Pair<K, V>` is the made class's.
extern "C" int printf(const char *, ...);

int built = 0, gone = 0;

template <class A, class B> struct Pair { A a; B b; };

template <class K, class V> struct Table {
    struct Left {
        K v;
        Left(K x);
        ~Left();
        int get() const;
        int get(int by) const;
        struct Deep { V w; V get() const; static int of(const Pair<K, V> &p); };
    };
    struct Right {
        V v;
        Right(V x);
        int get() const;
    };
    int v;
    int get() const;
    static int key(const Pair<V, K> &p);
};
template <class K, class V> Table<K, V>::Left::Left(K x) : v(static_cast<K>(x + 1)) { built++; }
template <class K, class V> Table<K, V>::Left::~Left() { gone++; }
template <class K, class V> int Table<K, V>::Left::get() const { return 1000 + static_cast<int>(v); }
template <class K, class V> int Table<K, V>::Left::get(int by) const { return get() * by + static_cast<int>(sizeof(K)); }
template <class K, class V> V Table<K, V>::Left::Deep::get() const { return static_cast<V>(w + w); }
template <class K, class V> int Table<K, V>::Left::Deep::of(const Pair<K, V> &p) { return static_cast<int>(p.a) * 10 + static_cast<int>(p.b); }
template <class K, class V> Table<K, V>::Right::Right(V x) : v(static_cast<V>(x + 2)) { built += 10; }
template <class K, class V> int Table<K, V>::Right::get() const { return 2000 + static_cast<int>(v); }
template <class K, class V> int Table<K, V>::get() const { return 3000 + v; }
template <class K, class V> int Table<K, V>::key(const Pair<V, K> &p) { return static_cast<int>(p.a) * 100 + static_cast<int>(p.b); }

int main() {
    {
        Table<char, int>::Left l(4);
        Table<char, int>::Right r(5);
        Table<int, char>::Left m(6);
        Table<char, int> t = { 7 };
        printf("%d %d %d %d\n", l.get(), l.get(2), r.get(), t.get());
        printf("%d %d\n", m.get(), m.get(2));
        Table<char, int>::Left::Deep d = { 8 };
        Pair<char, int> p = { 1, 2 };
        Pair<int, char> q = { 3, 4 };
        int of = Table<char, int>::Left::Deep::of(p);
        int key = Table<char, int>::key(q);
        printf("%d %d %d\n", d.get(), of, key);
    }
    printf("built %d gone %d\n", built, gone);
    return 0;
}
