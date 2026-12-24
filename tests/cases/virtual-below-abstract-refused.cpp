// [class.abstract]/2: a pure virtual of a second base that nothing below overrides leaves the class abstract,
// however far below the class that brought the base in; an object of it is refused.
struct A { int a; virtual int f() const; };
struct B { int b; virtual int g() const = 0; };
struct D : A, B { int d; };
struct E : D { int e; int f() const; };
int A::f() const { return 10; }
int E::f() const { return 50; }
int main() {
    E e;
    return e.f();
}
