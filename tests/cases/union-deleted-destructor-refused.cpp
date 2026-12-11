// [class.union]/2: a member whose class has its own destructor deletes the union's implicit one. Every place
// a union is destroyed would have to refuse it, as for one written '= delete', so the union is refused.
struct S { ~S() {} };
union U { S s; int i; U() : i(1) {} };
int main() { U u; return u.i; }
