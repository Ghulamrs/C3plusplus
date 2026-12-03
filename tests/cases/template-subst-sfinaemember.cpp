// A member template's SFINAE trial its substitution decides, -templates=subst (R5's sfinae-trials, step 2): the pattern read
// under the class's binding, its own parameter substituted; a missing member type drops it with no re-read and the other wins.
extern "C" int printf(const char *, ...);

struct A { typedef int type; int v; };
struct B { int v; };

struct S {
    template <class T> typename T::type pick(T *p) { return p->v + 100; }
    int pick(const void *) { return 2; }
};

struct H {     // a class template's would meet 3R-h's refusal of `T::type` in a member template's declaration, REF's as well
    int u;
    template <class T> typename T::type get(T *p) { return p->v + u; }
    int get(const void *) { return 1; }
};

int main() {
    A a = { 5 };
    B b = { 7 };
    S s;
    H h = { 40 };
    printf("%d %d %d %d\n", s.pick(&a), s.pick(&b), h.get(&a), h.get(&b));
    return 0;
}
