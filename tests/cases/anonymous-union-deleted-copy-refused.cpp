// [class.union]/2: a member of an anonymous union whose class has its own copy constructor deletes the
// enclosing class's implicit one - clang: "call to implicitly-deleted copy constructor of 'X'".
struct S { S() {} S(const S &) {} };
struct X { union { S s; int i; }; X() : i(0) {} };
int main() { X a; X b(a); return b.i; }
