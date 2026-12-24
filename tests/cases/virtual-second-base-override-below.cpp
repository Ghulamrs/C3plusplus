// Wrong in both modes (main 4faf4b91 too): a virtual function of a second base, overridden two classes down, is not reached
// through that base - the base subobject's table keeps the base's own function ([class.virtual]/2). cx-rvT.
extern "C" int printf(const char *, ...);
struct A1 { int a; A1() : a(1) {} virtual int f() const { return 10; } };
struct B1 { int b; B1() : b(2) {} virtual int g() const { return 20; } };
struct D1 : A1, B1 { int d; D1() : d(4) {} };
struct E1 : D1 { int e; E1() : e(5) {} int g() const { return 50; } };
int viaB(const B1 &r) { return r.g(); }
int viaD(const D1 &r) { return r.g(); }
int main() {
    E1 e;
    const B1 *p = &e;
    printf("%d %d %d %d\n", e.g(), viaB(e), viaD(e), p->g());
    return 0;
}
