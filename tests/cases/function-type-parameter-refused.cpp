// The same adjustment makes these two one function ([dcl.fct]/5), so the second definition is refused.
int apply(int f(int), int v) { return f(v); }
int apply(int (*f)(int), int v) { return f(v) + 1; }
int inc(int k) { return k + 1; }
int main() { return apply(inc, 1); }
