// A trial judged from the read, -templates=subst: a return `decltype` the binding makes ill-formed drops its candidate, and
// each shape is asked where it forms and where it does not - a member the class lacks, a member of a scalar, a const object,
// `T()` of a class with no default constructor, an operator over pointers or a double, a free function, an array member.
extern "C" int printf(const char *, ...);

struct S { int size() const { return 7; } int bump() { return 8; } int n; int arr[3]; S *next; static int count() { return 9; } };
struct E { int other; };
struct NoDefault { NoDefault(int); int size() const { return 3; } int n; };
NoDefault::NoDefault(int v) : n(v) {}
struct Hidden { int size() const { return 4; } private: Hidden(); };
struct Base { int size() const { return 5; } };
struct Heir : Base { int own; };
struct Typed { typedef int size; };

int once(int v) { return v + 1; }
double weigh(const S &s) { return s.n * 0.5; }
int &slot(S &s) { return s.n; }

template <class T> auto call(const T &t, int) -> decltype(t.size()) { return t.size(); }
template <class T> long call(const T &, long) { return -1; }
template <class T> auto data(const T &t, int) -> decltype(t.n) { return t.n; }
template <class T> long data(const T &, long) { return -2; }
template <class T> auto bump(T &t, int) -> decltype(t.bump()) { return t.bump(); }
template <class T> long bump(T &, long) { return -3; }
template <class T> auto through(T t, int) -> decltype(t->size()) { return t->size(); }
template <class T> long through(T, long) { return -4; }
template <class T> auto made(const T &t, int) -> decltype(T().size()) { return t.size(); }
template <class T> long made(const T &, long) { return -5; }
template <class T> decltype(T() + T()) sum(T t, int) { return t + t; }
template <class T> long sum(T, long) { return -6; }
template <class T> decltype(-T()) minus(T t, int) { return -t; }
template <class T> long minus(T, long) { return -7; }
template <class T> decltype(T() * T()) times(T t, int) { return t * 4; }
template <class T> long times(T, long) { return -8; }
template <class T> decltype(T() % T()) rest(T t, int) { return static_cast<int>(t) % 4; }
template <class T> long rest(T, long) { return -12; }
template <class T> auto viaFree(T t, int) -> decltype(once(t)) { return once(t); }
template <class T> auto viaClass(const T &t, int) -> decltype(weigh(t)) { return weigh(t); }
template <class T> long viaClass(const T &, long) { return -9; }
template <class T> auto viaSlot(T &t, int) -> decltype(slot(t)) { return slot(t); }
template <class T> auto chained(T t, int) -> decltype(t.next->n) { return t.next->n; }
template <class T> long chained(T, long) { return -10; }
template <class T> auto element(T &t, int) -> decltype(t.arr[1]) { return t.arr[1]; }
template <class T> long element(T &, long) { return -11; }

int show(long v) { return static_cast<int>(v); }

int main() {
    S s = { 6, { 1, 2, 3 }, 0 };
    s.next = &s;
    const S fixed = { 5, { 4, 5, 6 }, 0 };
    E e = { 1 };
    NoDefault nd(3);
    Heir h; h.own = 1;
    Typed ty;
    int i = 5; double d = 2.5; char c = 'a';
    printf("call %d %d %d %d %d\n", show(call(s, 0)), show(call(e, 0)), show(call(i, 0)), show(call(h, 0)), show(call(ty, 0)));
    printf("data %d %d %d\n", show(data(s, 0)), show(data(e, 0)), show(data(d, 0)));
    printf("bump %d %d %d\n", show(bump(s, 0)), show(bump(fixed, 0)), show(bump(e, 0)));
    printf("through %d %d %d %d\n", show(through(&s, 0)), show(through(&e, 0)), show(through(&i, 0)), show(through(i, 0)));
    printf("made %d %d %d\n", show(made(nd, 0)), show(made(e, 0)), show(made(i, 0)));
    printf("sum %d %d\n", show(sum(i, 0)), show(sum(&s, 0)));
    printf("minus %d %d\n", show(minus(i, 0)), show(minus(&i, 0)));
    printf("times %d %d %d\n", show(times(i, 0)), show(times(&i, 0)), show(rest(d, 0)));
    printf("free %d %d %g %d\n", viaFree(i, 0), viaFree(c, 0), viaClass(s, 0), show(viaClass(e, 0)));
    viaSlot(s, 0) = 30;
    element(s, 0) = 40;
    printf("slot %d %d\n", s.n, s.arr[1]);
    printf("chained %d %d %d\n", show(chained(s, 0)), show(chained(e, 0)), show(chained(i, 0)));
    printf("element %d %d %d\n", show(element(s, 0)), show(element(fixed, 0)), show(element(e, 0)));
    return static_cast<int>(sizeof(Hidden)) - 1;
}
