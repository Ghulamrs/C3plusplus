// A member template's formed trial declared from its substituted signature, its body owed until chosen (R5's sfinae-trials,
// step 3, -templates=subst): bodies that call other member templates, a const one, a class template's, one never chosen.
extern "C" int printf(const char *, ...);

namespace N {
struct Acc {
    int total;
    template <class T> int add(T v) { total += twice(v); return total; }
    template <class T> int twice(T v) const { return static_cast<int>(v) * 2; }
    int add(long v) { total += 1000; return static_cast<int>(v); }
};

template <class C> struct Box {
    C held;
    template <class U> C scaled(U by) const { return held * static_cast<C>(by); }
    template <class U> int same(U *) { return 1; }
    int same(const Box *) { return 2; }
};
}

int main() {
    N::Acc a = { 0 };
    a.add(3);
    a.add(2.5);
    N::Box<int> b = { 7 };
    const N::Box<int> &cb = b;
    int x = 0;
    printf("%d %d %d %d %d\n", a.total, cb.scaled(3), b.same(&x), b.same(&cb), a.twice('a'));
    return 0;
}
