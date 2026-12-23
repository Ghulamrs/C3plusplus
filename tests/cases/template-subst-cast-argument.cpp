// `f(static_cast<A &&>(a))` in a body made from its one read: the cast is an lvalue where A is a reference and an xvalue
// where it is not ([expr.static.cast]/1, /3, [dcl.ref]/6), which chooses the overload; either names the caller's object.
extern "C" int printf(const char *, ...);

int kind(int &) { return 1; }
int kind(const int &) { return 2; }
int kind(int &&) { return 3; }
int kind(double &&) { return 4; }
int kind(double &) { return 5; }

int bump(int &x) { x += 10; return 0; }
int bump(int &&x) { x += 100; return 0; }

template <class T> int once(T &&t) { return kind(static_cast<T &&>(t)); }
template <class T> int lvalue(T &&t) { return kind(static_cast<T &>(t)); }
template <class T> int change(T &&t) { return bump(static_cast<T &&>(t)); }
int four(int a, int b, int c, int d) { return a * 1000 + b * 100 + c * 10 + d; }
template <class... A> int each(A &&... a) { return four(kind(static_cast<A &&>(a))...); }

int chain() { return 0; }
template <class T, class... A> int chain(T &&t, A &&... a) { t = t + 1; return kind(static_cast<T &&>(t)) + 10 * chain(static_cast<A &&>(a)...); }

struct S { int v; };
int by(S &s) { s.v++; return 6; }
int by(const S &) { return 7; }
template <class T> int object(T &&t) { return by(static_cast<T &>(t)); }

int main() {
    int i = 1;
    const int c = 2;
    double d = 1.5;
    printf("%d %d %d\n", once(i), once(c), once(3));
    printf("%d %d %d\n", once(d), once(2.5), once(static_cast<int &&>(i)));
    printf("%d %d %d\n", lvalue(i), lvalue(c), lvalue(3));
    int r = change(i);
    printf("%d %d\n", r, i);
    r = change(static_cast<int &&>(i));
    printf("%d %d\n", r, i);
    printf("%d\n", each(i, c, 3, d));
    r = chain(i, 4, d, static_cast<int &&>(i));
    printf("%d %d %d\n", r, i, (int)(d * 10));
    S s = { 1 };
    const S k = { 5 };
    r = object(s);
    printf("%d %d %d\n", r, object(k), s.v);
    return 0;
}
