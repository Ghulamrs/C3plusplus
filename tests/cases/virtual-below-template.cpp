// [class.virtual]/2: a second base's virtual overridden below the class that brought the base in, where the middle
// class, the lowest, or both are class templates.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
int B::g() const { return 20; }
struct D : A, B { int d; D(); };
D::D() : d(4) {}

template <class T> struct Mid : A, B {
    T m;
    Mid() : m(4) {}
};
template <class T> struct Low : Mid<T> {
    T l;
    Low() : l(5) {}
    int g() const { return 50 + static_cast<int>(sizeof(T)); }
};
struct Plain : Mid<char> { int p; Plain(); int g() const; };
Plain::Plain() : p(6) {}
int Plain::g() const { return 60 + m; }
template <class T> struct Under : D {
    T u;
    Under() : u(7) {}
    int g() const { return 70 + static_cast<int>(sizeof(T)) + b; }
};
template <class T> struct Last : Under<T> {
    int f() const { return 80; }
};

int gOf(const B &x) { return x.g(); }
int gOfD(const D &x) { return x.g(); }
template <class T> int gOfMid(const Mid<T> &x) { return x.g(); }

int main() {
    Mid<int> mid;
    Low<int> low;
    Low<char> small;
    Plain plain;
    Under<short> under;
    Last<int> last;
    printf("%d %d %d %d\n", gOf(mid), gOf(low), gOf(small), gOf(plain));
    printf("%d %d %d %d\n", gOfMid(mid), gOfMid(low), gOfMid(small), gOfMid(plain));
    printf("%d %d %d %d\n", gOf(under), gOfD(under), gOf(last), gOfD(last));
    printf("%d %d %d %d %d\n", low.g(), small.g(), plain.g(), under.g(), last.g());
    return 0;
}
