// [dcl.init]/7: a const object of a class with no default constructor of its own needs an initialiser, a static member too.
struct Q { int a; };
struct C { static const Q m; };
const Q C::m;
int main() { return C::m.a; }
