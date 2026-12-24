// [class.virtual]/2, [class.static.mfct]/2: a static member of the name and parameters of a second base's virtual,
// declared below the class that brought the base in, is refused as one over a direct base's is.
struct A { int a; virtual int f() const; };
struct B { int b; virtual int g() const; };
struct D : A, B { int d; };
struct E : D { int e; static int g(); };
int A::f() const { return 10; }
int B::g() const { return 20; }
int E::g() { return 50; }
int main() {
    E e;
    return e.f();
}
