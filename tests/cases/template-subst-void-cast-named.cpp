// cx-m87an: `static_cast<void>(t)` in a template body discards t ([expr.static.cast]/6): the read records the cast void as
// written, so a class with a conversion function to a scalar is never converted - under -templates=subst as by replay.
extern "C" int printf(const char *, ...);

struct Quiet {
    int n;
    operator int() const;
};
Quiet::operator int() const { printf("converted\n"); return n; }

template <class T> struct Box { T v; };

template <class T> int named(const T &r) { static_cast<void>(r); return r.n + 1; }
template <class T> int local(T t) { static_cast<void>(t); static_cast<void>((t)); return t.n + 2; }
template <class T> int comma(const T &r) { int k = (static_cast<void>(r), 6); return r.n + k; }
template <class T> int arms(const T &r, bool b) { b ? static_cast<void>(r) : (void)r; return r.n + 3; }
template <class T> int member(const Box<T> &b) { static_cast<void>(b.v); return b.v.n + 4; }
template <class T> int scalar(T n) { static_cast<void>(n); return static_cast<int>(n) + 5; }

int main() {
    Quiet q = { 4 };
    Box<Quiet> b = { { 7 } };
    printf("%d %d %d\n", named(q), local(q), comma(q));
    printf("%d %d %d %d\n", arms(q, true), arms(q, false), member(b), scalar(2.5));
    return 0;
}
