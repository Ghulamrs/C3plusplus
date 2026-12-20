#include <cstdio>
struct P { int a; double b; };
struct Span { int from; int to; };
template <class T> int pick(T t) { P p = P{t, 2.5}; return p.a; }
template <class T> int span(T t) { Span s = Span{t, 1}; return s.from; }
int main() {
    printf("%d %d %d %d\n", pick(3), pick('a'), pick((short)4), span(true));
    return 0;
}
