// One template name called with one binding after another: a call's candidates are its own deductions', no earlier call's.
extern "C" int printf(const char *, ...);
template <class T> int rest(T, int) { return (int)sizeof(T); }
template <class T> int rest(T *, long) { return 100; }
template <class T> int one(T) { return (int)sizeof(T); }
template <class T> int ref(const T &) { return (int)sizeof(T); }
template <class T> int ref(T *) { return 50; }
namespace n { struct A { char c[3]; }; template <class T> int adl(T, int) { return 60; } int adl(A, long) { return 61; } }
template <class T> int adl(T, char) { return 62; }
template <> int one<short>(short) { return 77; }
template <class T> int spec(T) { return 1; }
template <> int spec<int>(int) { return 2; }
int spec(char) { return 3; }
template <class T, class U> int pair(T, U) { return (int)(sizeof(T) * 10 + sizeof(U)); }
template <class T> int pair(T, T) { return 1000 + (int)sizeof(T); }
template <class... A> int count(A...) { return (int)sizeof...(A); }
template <class T> struct Use { int f(T t) { return one(t) + rest(t, 0) + ref(t); } };
template <class T> int via(T t) { return one(t) * 1000 + pair(t, 'c') + pair(t, t) + count(t, 1); }
int main() {
    int i = 1; double d = 2; char c = 'c'; short s = 3; n::A a;
    printf("%d %d %d %d\n", rest(i, 0), rest(d, 0), rest(c, 0), rest(&i, 0L));
    printf("%d %d %d %d %d\n", one(i), one(d), one(c), one(s), one<char>(5));
    printf("%d %d %d %d\n", ref(i), ref(d), ref(&i), ref("ab"));
    printf("%d %d %d\n", adl(a, 1L), n::adl(a, 1), adl(i, 'c'));
    printf("%d %d %d %d\n", spec(i), spec(c), spec(d), spec<>(c));
    printf("%d %d %d %d\n", pair(i, d), pair(d, i), pair(i, i), pair(d, d));
    printf("%d %d %d\n", count(), count(i), count(i, d));
    Use<int> u; Use<double> w; Use<short> x;
    printf("%d %d %d %d %d\n", u.f(1), w.f(1), x.f(1), via(1), via(2.5));
    return 0;
}
