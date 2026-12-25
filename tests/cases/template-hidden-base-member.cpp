// [class.mfct.non-static]/3: `C::m` in a class template's member, C an ordinary base of its dependent one, which the definition
// cannot see: the object's own once the arguments are given, read, stepped and written, mutable in a const member.
extern "C" int printf(const char *, ...);

struct Count { int uses; mutable int seen; };
template <class T> struct Base : Count { T value; };
template <class T> struct Counted : Base<T> {
    int total() const { Count::seen++; return Count::uses * 10 + Count::seen; }
    void use(int n) { Count::uses += n; ++Count::uses; if (Count::uses > 100) Count::uses = 0; }
    T scaled() const { return Base<T>::value * Count::uses; }
};

int main() {
    Counted<int> a;
    a.uses = 1, a.seen = 0, a.value = 3;
    a.use(2);
    int first = a.total(), second = a.total();
    printf("%d %d %d\n", first, second, a.scaled());
    Counted<double> b;
    b.uses = 100, b.seen = 4, b.value = 0.5;
    b.use(1);
    first = b.total();
    b.use(4);
    printf("%d %.1f\n", first, b.scaled());
    return 0;
}
