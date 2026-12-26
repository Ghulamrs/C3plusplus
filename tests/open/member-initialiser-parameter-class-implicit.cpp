// A class template's member initialised by `T(7)`, T a class: a constructor nobody wrote and a written one alike build the member from it
// ([class.base.init]/9). The lowering refuses both: "a member copied from what is not an object".
extern "C" int printf(const char *, ...);

struct Money { int cents; Money() : cents(1) {} explicit Money(int c) : cents(c) {} };
template <class T> struct Purse { T all = T(7); int mark = 2; };
template <class T> struct Written { T all = T(7); int mark; Written() : mark(3) {} };

int main() {
    Purse<Money> p;
    Written<Money> w;
    printf("%d %d %d %d\n", p.all.cents, p.mark, w.all.cents, w.mark);
    return 0;
}
