// A member's own initialiser may name another member ([class.mem]/4, [expr.prim.general]/3): the constructor nobody wrote reads it too, in a
// plain class, in a class template and through `this`.
extern "C" int printf(const char *, ...);

struct Span { int from = 3; int to = from + 4; const int *at = &from; };
template <class T> struct Held { T value = T(5); const T *where = &value; T twice = this->value * 2; };

int main() {
    Span s;
    Held<double> h;
    printf("%d %d %d\n", s.from, s.to, *s.at);
    printf("%.1f %.1f\n", *h.where, h.twice);
    return 0;
}
