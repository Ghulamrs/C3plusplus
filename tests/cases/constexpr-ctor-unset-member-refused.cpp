// [dcl.constexpr]/4: a constexpr constructor leaves no member uninitialised.
struct P { int a, b; constexpr P(int x) : a(x) {} };
int main() { P p(3); return p.a - 3; }
