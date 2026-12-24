// A constructor and a destructor defined out of line under parameter names of their own, which the bodies spell ([temp.mem.func]/1).
extern "C" int printf(const char *, ...);

template <class T> struct Box {
    T v;
    Box(T a);
    ~Box();
    int g();
};
template <class X> Box<X>::Box(X a) : v(a) { X w = a; v = static_cast<X>(w + 1); }
template <class Y> Box<Y>::~Box() { Y w = v; printf("~%d\n", static_cast<int>(w)); }
template <class Z> int Box<Z>::g() { Z q = v; return q; }

int main() {
    Box<int> b(3);
    Box<char> c(4);
    printf("%d %d\n", b.g(), c.g());
    return 0;
}
