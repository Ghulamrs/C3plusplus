// Open: refused by name in both modes ("a using-declaration inside a class is not supported yet here"): found by cx-mend6.
// [namespace.udecl]/15, [class.access]/1: a class that redeclares its private base's protected member by a using-declaration
// reaches it by its name, gives it the access the declaration stands under, and so does a class template's.
extern "C" int printf(const char *, ...);
class Held { protected: int kept() { return 2; } int n; public: Held() : n(5) {} };
class Again : Held { using Held::kept; public: int g() { return kept(); } using Held::n; };
template <class T> struct Base { protected: T f() { return T(3); } };
template <class T> struct Derived : private Base<T> { using Base<T>::f; T g() { return f() + 1; } };
int main() {
    Again a; Derived<int> d;
    printf("%d %d %d %d\n", a.g(), a.n, d.f(), d.g());
    return 0;
}
