// A constructor that leaves out a member array of a class whose const member nothing sets: [class.ctor]/5 deletes that class's
// default constructor, so there is nothing to build an element with.
struct Node { const int v; };
struct S { Node a[2]; int n; S() : n(0) {} };
int main() { S s; return s.n; }
