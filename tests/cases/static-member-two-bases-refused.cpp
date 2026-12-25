// [class.member.lookup]/6: two bases each declare g, and D::g names neither.
struct A { static int g() { return 1; } };
struct B { static int g() { return 2; } };
struct D : A, B {};
int main() { return D::g(); }
