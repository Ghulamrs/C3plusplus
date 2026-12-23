// [temp.dep.constexpr]: a class template's own enumerator over its non-type parameter, named in a member's body made from the
// read (-templates=subst), is the made class's.
// And a class whose folded static member has another value under each binding, beside its parameter named in a body.
extern "C" int printf(const char *, ...);

template <int K, class T> struct Scale {
    enum { twice = K * 2, next, low = 3 - K };
    T v;
    int get() const { return twice + next * 100; }
    int below() const { return low; }
    T times() const { return static_cast<T>(v * twice); }
    int both() const { return K + twice; }
    static int fixed() { return next; }
    int out() const;
};
template <int J, class U> int Scale<J, U>::out() const { return J * 10 + next; }

template <class T> struct Typed {
    enum { bytes = sizeof(T) };
    T v;
    int more() const { return bytes + 100; }
};

template <class T, T v> struct Constant {
    static const T value = v;
    T get() const { return v; }
    operator T() const { return v; }
    int sum() const { return value + v; }
};
template <int N> struct Sized {
    static const int size = N * 2 + 1;
    enum { half = N / 2 };
    int count() const { return size + N * 100; }
    int halves() const { return half + size * 100; }
};

int main() {
    Scale<3, short> a = { 5 };
    Scale<10, double> b = { 0.25 };
    printf("%d %d %d %d\n", a.get(), a.below(), (int)a.times(), a.both());
    printf("%d %d %.1f %d\n", b.get(), b.below(), b.times(), b.both());
    printf("%d %d %d %d\n", a.fixed(), b.fixed(), a.out(), b.out());
    Constant<int, 7> seven;
    Constant<char, 'q'> q;
    Constant<unsigned, 9u> nine;
    printf("%d %d %c %c %u\n", seven.get(), (int)seven, q.get(), (char)q, nine.get());
    printf("%d %d %d\n", seven.sum(), q.sum(), nine.sum());
    printf("%d %d %d %d\n", Sized<2>().count(), Sized<5>().count(), Sized<2>().halves(), Sized<5>().halves());
    printf("%d %d %d\n", Typed<short>().more(), Typed<double>().more(), (int)Typed<double>::bytes);
    return 0;
}
