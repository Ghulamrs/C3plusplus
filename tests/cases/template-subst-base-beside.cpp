// M8.6: a class template over a base that is its parameter itself, or a class template-id written beside a class of the
// program's, made from its read: each base laid, built, guarded and destroyed in its place of the list.
#include "lifetime.h"

static int armed = 0;
struct Thrower { int k; Thrower(); };
Thrower::Thrower() : k(armed) { if (armed != 0) throw armed; }

struct Fixed { char c; int f; Fixed(); ~Fixed(); };
Fixed::Fixed() : c('f'), f(1) { lfBuilt(this, "Fixed"); printf("Fixed "); }
Fixed::~Fixed() { lfGone(this, "Fixed"); printf("~Fixed "); }
struct Given { double g; Given(); ~Given(); int give() const { return static_cast<int>(g); } };
Given::Given() : g(2) { lfBuilt(this, "Given"); printf("Given "); }
Given::~Given() { lfGone(this, "Given"); printf("~Given "); }
struct Empty {};
template <class T> struct Held {
    T h;
    Held() : h(3) { lfBuilt(&h, "Held"); printf("Held "); }
    ~Held() { lfGone(&h, "Held"); printf("~Held "); }
};

template <class B> struct Bare : B { int b() const { return this->give() + 1; } };
template <class B, class T> struct Mix : B, Fixed, Held<T> {
    Thrower th;
    T own;
    Mix() : own(4) { printf("Mix "); }
    ~Mix() { printf("~Mix "); }
    int sum() const { return this->give() + f + static_cast<int>(this->h + own); }
};
template <class B> struct Last : Fixed, private B {
    Last() { f = 10; }
};
template <class B> struct After : Empty, Fixed, B {
    char z;
    After() : z('z') {}
    int all() const { return f + this->give(); }
};

int main() {
    lfWatch();
    {
        Bare<Given> bare;
        Mix<Given, short> mix;
        printf("\n%d %d %c\n", bare.b(), mix.sum(), mix.c);
        Last<Empty> last;
        After<const Given> after;
        Given &g = mix;
        g.g = 7;
        printf("\n%d %d %c %d\n", last.f, after.all(), after.z, mix.sum());
    }
    printf("\n");
    armed = 5;
    try {
        Mix<Given, int> never;
        printf("built %d\n", never.own);
    } catch (int e) {
        printf("caught %d\n", e);
        e = 0;
    }
    armed = 0;
    return 0;
}
