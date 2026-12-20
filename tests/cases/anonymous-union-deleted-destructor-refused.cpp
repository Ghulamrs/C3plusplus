// [class.union]/2: a member of an anonymous union whose class has its own destructor deletes the enclosing
// class's implicit one. A deleted destructor is refused by name, as one written '= delete' is.
struct S { ~S() {} };
struct X { union { S s; int i; }; };
int main() { X x; return x.i; }
