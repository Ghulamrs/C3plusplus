enum class E { a, b };
E now(int x) { return x ? E::b : E::a; }
template <class T> struct W { T v; T get() const { return v; } };
template <class T> int f(const W<T> &w) { int k = now(w.get()); return k; }
int main() { W<int> w = {1}; return f(w); }
