// A class template's static data members of its own types: the class itself, a pointer to it, an array of it, a class nested in it,
// its enumeration, a pointer to a pointer; each defined outside the class, one under its own name for the parameter.
extern "C" int printf(const char *, ...);

template <class T> class Registry {
public:
    enum Mode { Quiet, Loud = 4 };
    struct Entry { T key; Entry *next; int hits; };
    static Registry &instance() { return only; }
    static Registry *current() { return top; }
    Entry *add(Entry *e, T key) { e->key = key; e->next = head; e->hits = 0; head = e; count++; return e; }
    static Entry *find(T key) {
        for (Entry *e = head; e != 0; e = e->next)
            if (e->key == key) { e->hits++; return e; }
        return &missing;
    }
    static void enter(Registry *r) { r->outer = top; top = r; last = &top; }
    static void leave() { top = (*last)->outer; }
    static void set(Mode m) { mode = m; }
    static bool loud() { return mode == Loud; }
    int count;
    Registry *outer;
private:
    static Registry only;
    static Registry *top;
    static Registry **last;
    static Entry *head;
    static Entry missing;
    static Mode mode;
};
template <class T> Registry<T> Registry<T>::only;
template <class T> Registry<T> *Registry<T>::top = 0;
template <class T> Registry<T> **Registry<T>::last;
template <class T> typename Registry<T>::Entry *Registry<T>::head;
template <class K> typename Registry<K>::Entry Registry<K>::missing;
template <class T> typename Registry<T>::Mode Registry<T>::mode;

template <class T, int N> struct Pool {
    T value;
    static Pool spare[N];
    static int used;
    static Pool *take(T v) { Pool *p = &spare[used++]; p->value = v; return p; }
    static int left() { return N - used; }
};
template <class T, int N> Pool<T, N> Pool<T, N>::spare[N];
template <class T, int N> int Pool<T, N>::used;

template <class T> struct Counted {
    T v;
    static const Counted zero;
    explicit Counted(T x) : v(x) { printf("counted %d\n", static_cast<int>(sizeof(T))); }
    ~Counted() { v = 0; }
    bool isZero() const { return this == &zero; }
};
template <class T> const Counted<T> Counted<T>::zero = Counted<T>(0);

template <class T> void use(T a, T b) {
    typedef Registry<T> R;
    typename R::Entry x, y;
    R::instance().add(&x, a);
    R::instance().add(&y, b);
    R::find(a);
    R::find(a);
    R::find(static_cast<T>(99));
    printf("%d %d %d\n", x.hits, y.hits, R::instance().count);
    R mine, &shared = R::instance();
    R::enter(&shared);
    R::enter(&mine);
    printf("%d %d\n", R::current() == &mine, mine.outer == &shared);
    R::leave();
    printf("%d %d", R::current() == &shared, R::loud());
    R::set(R::Loud);
    printf(" %d\n", R::loud());
}

int main() {
    use<int>(3, 5);
    use<char>('a', 'b');
    Pool<short, 3>::take(7);
    Pool<short, 3> *p = Pool<short, 3>::take(8);
    printf("%d %d %d\n", (p - 1)->value, p->value, Pool<short, 3>::left());
    printf("%d\n", Pool<double, 2>::left());
    printf("%d %d\n", Counted<int>::zero.isZero(), Counted<int>::zero.v);
    return 0;
}
