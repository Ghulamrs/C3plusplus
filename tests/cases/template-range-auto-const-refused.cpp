// [dcl.spec.auto]: `auto &` over a const range is a reference to const, asked under the binding.
struct V { int d[2]; int *begin() { return d; } int *end() { return d + 2; } const int *begin() const { return d; } const int *end() const { return d + 2; } };
template <class C> void f(const C &c) { for (auto &e : c) e = 1; }
int main() { V v = {{1, 2}}; f(v); return 0; }
