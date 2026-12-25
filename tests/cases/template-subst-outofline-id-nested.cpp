// The whole form of template-subst-outofline-id-member, a nested class in Map and its second tree held by pointer.
// A member of a class template defined out of line whose body reaches into a data member typed by a class template-id over
// the class's parameters (`tree_.key()`, `at->v`): made from the read under -templates=subst as one held in its class is.
// The definition under other names for the parameters, before and after the first use, a constructor, a destructor, a
// static member function, a template template parameter's id and a nested class's member. .expected is clang's output.
extern "C" int printf(const char *, ...);

template <class A, class B> struct Pair {
    A a;
    B b;
};
template <class E> struct Tree {
    E top;
    int n;
    int key() const;
    static int twice(int v);
};
template <class E> int Tree<E>::key() const { return n * 10; }
template <class E> int Tree<E>::twice(int v) { return v * 2; }

template <class K, class V> struct Map {
    Tree<Pair<K, V> > tree_;
    Tree<Pair<V, K> > *back_;
    Map(K k, V v);
    ~Map();
    int sum() const;
    int first() const;
    static int twice(int v);
    struct In {
        Tree<K> held;
        int get() const;
    };
};
template <class K, class V> Map<K, V>::Map(K k, V v) : back_(0) {
    tree_.top.a = k;
    tree_.top.b = v;
    tree_.n = 1;
}
template <class K, class V> Map<K, V>::~Map() { printf("~Map %d\n", tree_.n); }
// Its own names for the class's parameters, the other way round.
template <class V, class K> int Map<V, K>::sum() const { return tree_.key() * 1000 + static_cast<int>(tree_.top.a) + (back_ != 0 ? back_->n : 0); }
template <class K, class V> int Map<K, V>::twice(int v) { return Tree<Pair<K, V> >::twice(v) + 1; }
template <class K, class V> int Map<K, V>::In::get() const { return held.n + static_cast<int>(sizeof(held.top)); }

template <class T> struct Box {
    T v;
};
template <template <class> class C, class T> struct Link {
    C<T> *at;
    C<T> own;
    int get() const;
    void set(T v);
};
template <template <class> class C, class T> int Link<C, T>::get() const { return at != 0 ? static_cast<int>(at->v) : -1; }
template <template <class> class C, class T> void Link<C, T>::set(T v) { own.v = v; at = &own; }

int use() {
    Map<int, char> m(3, 'a');
    return m.first();
}
// Defined after its first use.
template <class K, class V> int Map<K, V>::first() const { return static_cast<int>(tree_.top.b) + tree_.n; }

int main() {
    Map<int, char> m(3, 4);
    Map<short, long long> n(5, 6);
    Tree<Pair<char, int> > t;
    t.n = 7;
    m.back_ = &t;
    Map<int, char>::In in;
    in.held.n = 2;
    Link<Box, int> k;
    Link<Box, char> e;
    k.set(9);
    e.at = 0;
    printf("%d %d %d\n", m.sum(), n.sum(), use());
    printf("%d %d %d\n", Map<int, char>::twice(4), in.get(), n.first());
    printf("%d %d\n", k.get(), e.get());
    return 0;
}
