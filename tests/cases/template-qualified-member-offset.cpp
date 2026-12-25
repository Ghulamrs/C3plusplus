// [class.qual]: a class template's own member and an ordinary base's named through their class in its members, where the binding
// lays them past bases of other sizes: written, read back by the plain name, and through a pointer.
extern "C" int printf(const char *, ...);

struct Tag { short tag; char mark; };
struct Wide { double w[2]; };
template <class T> struct Store { T held[3]; };

template <class T> struct Row : Store<T>, Wide, Tag {
    char lead;
    T value;
    int n;
    void set(T v, int k);
    T own() const { return Row<T>::value; }
    int sum() const { return Row<T>::n + Tag::tag + Tag::mark + static_cast<int>(Wide::w[1]); }
    int *count() { return &n; }
    bool same() const { return Row<T>::value == value && Row<T>::n == n && Tag::tag == this->tag; }
};
template <class T> void Row<T>::set(T v, int k) {
    Row<T>::value = v;
    Row<T>::n = k;
    Tag::tag = static_cast<short>(k + 1);
    Tag::mark = 5;
    Wide::w[1] = k * 2.0;
    ++Row<T>::n;
}

template <class T> void show(T v) {
    Row<T> r;
    r.lead = 'x';
    r.set(v, 10);
    printf("%d %d %d %d %d\n", static_cast<int>(r.own()), r.sum(), r.n, r.tag, static_cast<int>(r.same()));
    *r.count() = 40;
    printf("%d %c %d\n", r.sum(), r.lead, static_cast<int>(r.value));
}

int main() {
    show('a');
    show(7);
    show(2.5);
    return 0;
}
