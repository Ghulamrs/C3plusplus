// An expansion among a call's arguments is none, one or many, so a template's definition does not hold it to one
// ([temp.res]/8): each callee here takes two, by its only overload or by the other one than one argument would
// choose. A function, a constructor in each of its forms, a member, a class template's member, a type pack.
extern "C" int printf(const char *, ...);

int add(int a, int b) { return a + b; }
struct Two { int x; };
Two pick(int a, int b) { Two t; t.x = a - b; return t; }
int pick(int a) { return a * 100; }
struct Pt {
    int a, b;
    Pt(int x, int y);
    int dot(int x, int y) const;
};
Pt::Pt(int x, int y) : a(x), b(y) {}
int Pt::dot(int x, int y) const { return a * x + b * y; }

template <int... Ns> int notted() { return add((!Ns)...); }
template <int... Ns> int bare() { return add(Ns...); }
template <int... Ns> int beside() { return add(1, (Ns * 2)...); }
template <int... Ns> int chosen() { return pick((Ns * 2)...).x; }
template <int... Ns> int object() { Pt p((Ns + 1)...); return p.a * 10 + p.b; }
template <int... Ns> int braced() { Pt p{(Ns + 1)...}; Pt q = {(Ns + 2)...}; return p.a * 10 + p.b + q.a * 1000; }
template <int... Ns> int temporary() { return Pt((Ns + 1)...).b * 10; }
template <int... Ns> int made() { Pt *p = new Pt((Ns + 1)...); int r = p->a; delete p; return r; }
template <int... Ns> int member() { Pt p(1, 2); return p.dot((Ns + 1)...); }
template <class... Ts> int sizes() { return add(static_cast<int>(sizeof(Ts))...); }

template <int... Ns> struct Held {
    int m;
    Held() : m(add((Ns + 1)...)) {}
    int get() const { return add((!Ns)...); }
    static int far() { return pick((Ns * 2)...).x; }
};

int main() {
    printf("%d %d %d %d\n", notted<5, 0>(), bare<3, 4>(), beside<4>(), chosen<9, 4>());
    printf("%d %d %d %d\n", object<5, 7>(), braced<5, 7>(), temporary<5, 7>(), made<5, 7>());
    printf("%d %d\n", member<5, 7>(), sizes<char, short>());
    Held<5, 0> h;
    printf("%d %d %d\n", h.m, h.get(), Held<8, 3>::far());
    return 0;
}
