// [class.copy]/32: the constructor 'return r;' chooses is asked though the copy is elided - deleted here.
struct M { M() {} M(const M &) = delete; int a; }; M f() { M r; return r; } int main() { f(); return 0; }
