// `T(C::s);` can be a declaration, so it is one, and a function declares no member of C.
struct T { int v; T(int k = 0) : v(k) {} };
struct C { static int s; };
int C::s = 1;
int main() {
    T(C::s);
    return 0;
}
