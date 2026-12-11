// [class.union]/2: a member whose class has its own copy constructor deletes the union's implicit one -
// clang: "call to implicitly-deleted copy constructor of 'U'".
struct S { S() {} S(const S &) {} };
union U { S s; int i; U() : i(0) {} };
int main() { U a; U b(a); return b.i; }
