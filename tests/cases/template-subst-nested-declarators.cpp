// A class template's nested class defined with the data members it declares, `struct Span { ... } first, *last, all[N];`, public and
// private, inside another nested class, over the parameters and over none, its members read, written, copied and called.
extern "C" int printf(const char *, ...);

template <class A, class B> struct Two { A a; B b; };

template <class K, class V, int N> class Ledger {
public:
    struct Line {
        K key;
        struct Mark {
            Two<V, int> at;
            int read() const { return at.b; }
        } mark, *next;
        Line() : key(K()), next(0) { mark.at.a = V(); mark.at.b = 0; }
    } head;
    struct Tally { int hits, misses; } tally;
    Ledger() : used_(0) {
        tally.hits = tally.misses = 0;
        for (int i = 0; i < N; i++) rows_[i].left = 0;
    }
    bool add(const K &k, const V &v) {
        if (used_ == N) return false;
        rows_[used_].line.key = k;
        rows_[used_].line.mark.at.a = v;
        rows_[used_].line.mark.at.b = used_ + 1;
        rows_[used_].left = N - used_;
        if (used_ == 0) head = rows_[0].line;
        else rows_[used_ - 1].line.next = &rows_[used_].line.mark;
        used_++;
        return true;
    }
    const Line *find(const K &k) {
        for (int i = 0; i < used_; i++)
            if (rows_[i].line.key == k) {
                tally.hits++;
                return &rows_[i].line;
            }
        tally.misses++;
        return 0;
    }
    int left(int i) const { return rows_[i].left; }
private:
    struct Row {
        Line line;
        int left;
    } rows_[N];
    int used_;
};

template <class T> struct Range {
    struct { T low, high; } bound;
    struct Step { T by; T twice() const { return by + by; } } step;
    explicit Range(T l, T h) { bound.low = l; bound.high = h; step.by = 1; }
    int count() const { int n = 0; for (T t = bound.low; t < bound.high; t = t + step.twice()) n++; return n; }
};

int main() {
    Ledger<int, char, 3> l;
    l.add(7, 'a');
    l.add(9, 'b');
    l.add(11, 'c');
    printf("%d %d\n", l.add(13, 'd'), l.head.key);
    const Ledger<int, char, 3>::Line *at = l.find(9);
    printf("%c %d %c %d\n", at->mark.at.a, at->mark.read(), at->next->at.a, at->next->read());
    printf("%d %d %d %d\n", l.find(8) == 0, l.tally.hits, l.tally.misses, l.left(1));
    Ledger<char, double, 2> m;
    m.add('x', 2.5);
    m.add('y', 4.25);
    Ledger<char, double, 2> n(m);
    printf("%.2f %d %d %d\n", n.find('y')->mark.at.a, n.head.mark.read(), n.head.next == 0, m.tally.hits + n.tally.hits);
    Range<int> r(2, 9);
    Range<double> s(0.5, 6);
    printf("%d %d %d\n", r.count(), s.count(), (int)(sizeof(r) - sizeof(s) < 0u));
    return 0;
}
