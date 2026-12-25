// A nested class of a class template whose data members are class template-ids over the parameters, by value, by pointer and in a
// class nested in it, where nothing else in the class names them: a map of cells with an entry of its own.
extern "C" int printf(const char *, ...);

template <class E> struct Cell {
    E v;
    int uses;
    Cell() : v(E()), uses(0) {}
    void put(const E &e) { v = e; uses++; }
};
template <class A, class B> struct Two { A a; B b; };

template <class K, class V> class Table {
public:
    struct Entry {
        Cell<K> key;
        Cell<V> value;
        Two<K, V> *both;
        struct Mark { Two<V, int> at; int read() const { return at.b; } } mark;
        Entry() : both(0) { mark.at.b = 0; }
        bool is(const K &k) const { return key.uses != 0 && key.v == k; }
    };
    Table() : n_(0) {}
    Entry *add(const K &k, const V &v) {
        Entry *e = &all_[n_++];
        e->key.put(k);
        e->value.put(v);
        e->mark.at.a = v;
        e->mark.at.b = n_;
        return e;
    }
    const Entry *find(const K &k) const {
        for (int i = 0; i < n_; i++)
            if (all_[i].is(k)) return &all_[i];
        return 0;
    }
private:
    Entry all_[4];
    int n_;
};

template <class K, class V> class Shelf {
    struct Slot {
        struct Mark { Two<V, K> at; int row; };
        Cell<K> key;
        Cell<V> *value;
        Mark mark;
        Slot() : value(0) { mark.row = -1; }
        bool full() const { return value != 0 && mark.row >= 0; }
    };
    Slot slots_[3];
    Cell<V> kept_[3];
public:
    void put(int i, const K &k, const V &v) {
        Slot &s = slots_[i];
        kept_[i].put(v);
        s.key.put(k);
        s.value = &kept_[i];
        s.mark.at.a = v;
        s.mark.at.b = k;
        s.mark.row = i * 10;
    }
    int full() const { int n = 0; for (int i = 0; i < 3; i++) if (slots_[i].full()) n++; return n; }
    V back(int i) const { return slots_[i].mark.at.a; }
    int row(int i) const { return slots_[i].mark.row + slots_[i].key.uses; }
};

int main() {
    Table<int, char> t;
    t.add(7, 'a');
    t.add(9, 'b');
    Two<int, char> pair = { 1, 'z' };
    t.add(11, 'c')->both = &pair;
    const Table<int, char>::Entry *e = t.find(11);
    printf("%c %d %c %d\n", e->value.v, e->mark.read(), e->both->b, t.find(8) == 0);
    Table<char, double> d;
    d.add('x', 2.5);
    printf("%.1f %d %.1f\n", d.find('x')->value.v, d.find('x')->key.uses, d.find('x')->mark.at.a);
    Shelf<int, char> s;
    s.put(0, 5, 'm');
    s.put(2, 6, 'n');
    Shelf<short, double> w;
    w.put(1, 3, 7.5);
    printf("%d %c %d %d %.1f %d\n", s.full(), s.back(2), s.row(2), w.full(), w.back(1), w.row(0));
    return 0;
}
