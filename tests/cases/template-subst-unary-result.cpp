// A unary operator over the class another one returns an lvalue of (`*++at`, `**r`, `++*r`, `*++ ++n`): made from the read under
// -templates=subst with both operators chosen; `*r` returning its class by value is replayed by name. A made body holding
// one reached the lowering, which refused it, and the file was compiled again. .expected is clang's output.
extern "C" int printf(const char *, ...);

struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
    It &operator--() { --p; return *this; }
};
struct Row {
    It at;
    It &operator*() { return at; }
    const It &operator*() const { return at; }
};
struct Copy {
    It at;
    It operator*() const { return at; }
};
struct Num {
    int v;
    int operator*() const { return v * 2; }
};
Num &operator++(Num &n) { n.v += 10; return n; }

template <class I> int next(I at) { int a = *++at; return a; }
template <class I> int last(I &at) { int a = *(--at); int b = *++(++at); return a * 10 + b; }
template <class R> int both(R r) { int a = **r; int b = *++*r; return a * 10 + b; }
template <class R> int fixed(const R &r) { int a = **r; return a; }
template <class N> int twice(N n) { int k = *++n; int j = *++ ++n; return k * 100 + j; }
template <class R> int value(R r) { int a = **r; return a; }

int main() {
    int b[] = { 4, 5, 6, 7 };
    It bt = { b };
    Row r = { { b } };
    Copy c = { { b + 1 } };
    Num n = { 1 };
    int *q = b;
    int **w = &q;
    printf("%d %d\n", next(bt), next(q));
    ++bt;
    printf("%d\n", last(bt));
    printf("%d %d\n", both(r), fixed(r));
    printf("%d %d %d\n", twice(n), value(c), fixed(w));
    return 0;
}
