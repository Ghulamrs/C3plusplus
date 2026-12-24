// An explicit specialization of a function template is read where it is written: its body sees the names declared
// above it and no later one, and the primary's parameter name means nothing in it.
extern "C" int printf(const char *, ...);
template <class T> int f(T) { return 1; }
struct T { int v; };
int g(int) { return 10; }
template <> int f<int>(int x) { T t = { x }; return x > 5 ? f(x - 5) + 100 : g('c') + t.v; }
int g(char) { return 20; }
template <> int f(char c) { return g(c) + 3; }
namespace n {
template <class U> int h(U) { return 4; }
int k() { return 5; }
template <> int h<long long>(long long) { return k() + 1; }
}
template <class A, class B> int two(A, B) { return 7; }
template <> int two<int, char>(int a, char b) { return a + b; }
int main() {
    printf("%d %d %d %d\n", f(1), f(7), f('a'), f(2.0));
    printf("%d %d %d %d\n", n::h(1), n::h(1LL), two(1, 2), two(1, 'a'));
    return 0;
}
