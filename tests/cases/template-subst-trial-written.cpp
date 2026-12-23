// A trial whose signature writes a value beside a parameter (`enable_if<true, T>`, and `false`), names a pointer to member over
// it, or takes one value of a pack's class (`List<M>`), -templates=subst; and the bodies such signatures give: a parameter of
// `enable_if<sizeof(T) == 4, T>::type`, and an unnamed parameter bound to void.
extern "C" int printf(const char *, ...);

template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <int... Ns> struct List { char c; };
struct S { int v; double w; int f() { return v; } };
struct U { int v; };

template <class T> typename enable_if<true, T>::type kept(T t, int) { return t + 1; }
template <class T> int kept(T, long) { return -1; }
template <class T> typename enable_if<false, T>::type gone(T t, int) { return t + 1; }
template <class T> int gone(T, long) { return -2; }

template <class T> int member(T S::*, int) { return static_cast<int>(sizeof(T)); }
template <class T> int member(T, long) { return -3; }
template <class T> int reached(S &s, T S::*p) { return static_cast<int>(s.*p * 2); }

template <int... Ns, int M> int packed(List<Ns...>, List<M>) { return static_cast<int>(sizeof...(Ns)) * 10 + M; }
template <int... Ns> int packed(List<Ns...>, int) { return -6; }

template <class T> int held(T t, typename enable_if<sizeof(T) == 4, T>::type u) { return static_cast<int>(t + u); }
template <class T> int held(T, typename enable_if<sizeof(T) != 4, int>::type u) { return -u; }
template <class T, class = typename enable_if<sizeof(T) == 4>::type> int only(T t, int) { return static_cast<int>(t) * 2; }
template <class T> int only(T, long) { return -7; }
template <class T, class = typename enable_if<sizeof(T) == 4>::type> int lone(T t, int) { return static_cast<int>(t) * 2; }
template <class T> int lone(T, long) { return -7; }

int main() {
    S s; s.v = 11; s.w = 2;
    U u; u.v = 12;
    printf("%d %d\n", kept(1, 0), gone(1, 0));
    printf("%d %d %d\n", member(&S::v, 0), member(&S::w, 0), member(&U::v, 0));
    printf("%d %d %d\n", reached(s, &S::v), reached(s, &S::w), u.v);
    printf("%d %d\n", packed(List<1, 2, 3>(), List<9>()), packed(List<1, 2>(), 0));
    printf("%d %d\n", held(3, 4), held(2.5, 6));
    printf("%d %d\n", only(21, 0), lone(2.5, 0));
    return 0;
}
