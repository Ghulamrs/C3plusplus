// [class.union]/2: a member of an anonymous union whose class has its own default constructor deletes the
// enclosing class's implicit one - clang: "call to implicitly-deleted default constructor of 'X'".
struct S { S() {} };
struct X { union { S s; int i; }; };
int main() { X x; return x.i; }
