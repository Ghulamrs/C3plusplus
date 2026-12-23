// [dcl.init.list]/7: a class's static constant that fits a char for one argument and not for another, in braces.
extern "C" int printf(const char *, ...);
template <class T> struct S { static const int N = sizeof(T) * 60; int f() const { char c{N}; return c; } };
int main() { printf("%d %d\n", S<char>().f(), S<double>().f()); return 0; }
