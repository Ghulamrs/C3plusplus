// A block's function declaration hides the templates of its name, in a function, a template's body, a member's and a lambda's.
extern "C" int printf(const char *, ...);
template <class T> int h(T t) { int h(int); return h(t); }
int h(int) { return 6; }
template <class T> int g(T t) { int g(int); { int g(long); if (t == 2) return g(t); } return g(t); }
int g(int) { return 7; }
int g(long) { return 8; }
namespace n { template <class T> int k(T t) { int k(int); return k(t) + 1; } int k(int) { return 20; } }
template <class T> int fixed(T) { int fixed(int); return fixed(1); }
int fixed(int) { return 9; }
int over(long);
int over(int);
int narrow() { int over(long); return over(3); }
int over(long) { return 1; }
int over(int) { return 2; }
template <class T> int only(T) { return 30; }
int only(int) { return 31; }
int through() { int only(int); return only('c'); }
struct S { template <class T> int m(T t) { int h(int); return h(t); } };
template <class T> int lam(T t) { int h(int); auto f = [](T u) { return h(u); }; return f(t); }
int main() {
    S s;
    printf("%d %d\n", h(4L), h<int>(1));
    printf("%d %d\n", g(2), g(3L));
    printf("%d %d %d\n", n::k(4L), fixed(2.5), narrow());
    printf("%d %d\n", s.m(2L), lam(3L));
    printf("%d %d %d\n", only('c'), only(1), through());
    return 0;
}
