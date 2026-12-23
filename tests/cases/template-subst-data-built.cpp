// A class template's static data members of a class with constructors, defined out of line and made with no replay under
// -templates=subst: `(v)`, `(v, w)`, `= v`, `= X()`, `= X(v)`, `= T()` and no initialiser, each with its once-guard and its
// destructor's registration as the replay leaves them; a member enumerator as an array's bound, and values of an enumeration.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Tok {
    int id;
    Tok();
    Tok(int v);
    Tok(int v, double w);
    Tok(const Tok &o);
    ~Tok();
};
// The report is registered before the first object's destructor is, so it runs after the last one.
int watched;
static void built(const Tok *t) {
    if (watched == 0) { watched = 1; lfWatch(); }
    lfBuilt(t, "Tok");
}
Tok::Tok() : id(1) { built(this); }
Tok::Tok(int v) : id(v) { built(this); }
Tok::Tok(int v, double w) : id(v + (int)(w * 2)) { built(this); }
Tok::Tok(const Tok &o) : id(o.id) { built(this); }
Tok::~Tok() { lfGone(this, "Tok"); }

struct Plain { int a; double b; };
enum Tone { low = 3, high = 9 };

template <class T, class U> struct Hold {
    enum { Count = 3 };
    typedef Tok Own;
    static Tok paren;
    static Tok two;
    static Tok copied;
    static const Tok made;
    static Tok valued;
    static T param;
    static Tok bare;
    static Own own;
    static Tok unused;
    static U plain;
    static int arr[Count];
    static Tone tone;
    static Tone tones[2];
};
template <class T, class U> Tok Hold<T, U>::paren(21);
template <class T, class U> Tok Hold<T, U>::two(4, 2.5);
template <class T, class U> Tok Hold<T, U>::copied = 6;
template <class T, class U> const Tok Hold<T, U>::made = Tok();
template <class T, class U> Tok Hold<T, U>::valued = Tok(8);
template <class T, class U> T Hold<T, U>::param = T();
template <class T, class U> Tok Hold<T, U>::bare;
template <class A, class B> Tok Hold<A, B>::own = Own(12);
template <class T, class U> Tok Hold<T, U>::unused(99);
template <class T, class U> U Hold<T, U>::plain = U();
template <class T, class U> int Hold<T, U>::arr[Count] = { Count, 5, Count + 4 };
template <class T, class U> Tone Hold<T, U>::tone = high;
template <class T, class U> Tone Hold<T, U>::tones[2] = { low, high };

int sum() {
    typedef Hold<int, Plain> H;
    return H::paren.id + H::two.id * 10 + H::copied.id * 100 + H::made.id * 1000 + H::valued.id;
}

int main() {
    typedef Hold<Tok, Plain> H;
    printf("%d %d %d %d %d\n", H::paren.id, H::two.id, H::copied.id, H::made.id, H::valued.id);
    printf("%d %d %d %d %g\n", H::param.id, H::bare.id, H::own.id, H::plain.a, H::plain.b);
    printf("%d %d %d %d %d %d\n", H::arr[0], H::arr[1], H::arr[2], H::tone, H::tones[0], H::tones[1]);
    printf("%d %d\n", sum(), Hold<int, Plain>::param);
    return 0;
}
