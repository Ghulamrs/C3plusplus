// [namespace.memdef]/3: a friend defined in its class, with no argument of the class, is named by no lookup.
struct P { int x; friend int twice(int n) { return n + n; } friend int inp(const P &p) { return p.x; } };
int main() { P p; p.x = 2; return twice(inp(p)); }
