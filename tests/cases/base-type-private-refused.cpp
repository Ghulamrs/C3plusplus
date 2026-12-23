// [class.access]/1: a base's private typedef in a member's body.
extern "C" int printf(const char *, ...);
class B { typedef int T; }; struct D : B { int f() { T t = 3; return t; } }; int main() { D d; return d.f(); }
