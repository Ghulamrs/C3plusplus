// cx-m87aw: a bound class's lvalue passed to a base's reference ([dcl.init.ref]/5.1.1), the base at an offset: `B &` and
// `const B &`, beside an overload over another base, in a function template and a member.
extern "C" int printf(const char *, ...);
struct A { int a; };
struct B { int b; };
struct D : A, B { int d; };
struct E : D { int e; };
int plain(B &x) { return x.b; }
int fixed(const B &x) { return x.b * 10; }
int pick(A &x) { return x.a + 100; }
int pick(const B &x) { return x.b + 200; }
int pick(int x) { return x + 300; }
template <class T> int byRef(T &t) { return plain(t) + fixed(t); }
template <class T> int chosen(T &t) { return pick(t); }
template <class T> struct Use {
    int both(T &t) const { return plain(t) * 1000 + fixed(t); }
};
int main() {
    D d;
    d.a = 1; d.b = 2; d.d = 3;
    E e;
    e.a = 4; e.b = 5; e.d = 6; e.e = 7;
    B b;
    b.b = 8;
    int i = 9;
    printf("%d %d %d\n", byRef(d), byRef(e), byRef(b));
    printf("%d %d\n", chosen(b), chosen(i));
    Use<D> u;
    Use<E> v;
    printf("%d %d\n", u.both(d), v.both(e));
    return 0;
}
