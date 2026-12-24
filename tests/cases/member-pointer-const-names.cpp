// A const pointer to member in a Microsoft name: `Q` where a plain one writes `P`, in a variable's name, a
// by-value parameter's and behind another pointer; `R` where the member itself is const. tests/names.sh compares.
extern "C" int printf(const char *, ...);

struct S {
    int m;
    const int c;
    S();
    int get() const { return m; }
    int add(int x) { return m += x; }
    static int S::*const data;
    static int (S::*const code)() const;
    static int S::*plain;
};
S::S() : m(5), c(8) {}
int S::*const S::data = &S::m;
int (S::*const S::code)() const = &S::get;
int S::*S::plain = &S::m;

typedef int S::*Data;
typedef int (S::*Code)() const;
extern const Data held;
extern const Code heldCode;
extern const int S::*member;
const Data held = &S::m;
const Code heldCode = &S::get;
const int S::*member = &S::c;

int byPointer(const Data *p, const S &s) { return s.**p; }
int byCodePointer(const Code *p, const S &s) { return (s.**p)(); }
int byReference(const Data &p, const S &s) { return s.*p; }
int byConstValue(int S::*const p, int S::*const q, int S::*r, const S &s) { return s.*p + s.*q + s.*r; }
int byConstCode(int (S::*const p)() const, int (S::*q)() const, const S &s) { return (s.*p)() + (s.*q)(); }
int byConstMember(const int S::*p, const S &s) { return s.*p; }
int S::*const *where() { return &S::data; }
template <class T> struct W { static T v; static int get(T p, const S &s) { return s.*p; } };
template <class T> T W<T>::v = &S::m;

int main() {
    S s;
    s.add(1);
    printf("%d %d %d\n", byPointer(&held, s), byCodePointer(&heldCode, s), byReference(held, s));
    printf("%d %d %d\n", byConstValue(held, held, S::plain, s), byConstCode(heldCode, heldCode, s), byConstMember(member, s));
    printf("%d %d %d\n", s.**where(), (s.*S::code)(), W<int S::*const>::get(W<int S::*const>::v, s) + W<int S::*>::get(W<int S::*>::v, s));
    return 0;
}
