// [class.access.base]/5: a static member of a private base is not reached through the class derived from it.
struct Base { static int g() { return 5; } };
struct D : private Base {};
int main() { return D::g(); }
