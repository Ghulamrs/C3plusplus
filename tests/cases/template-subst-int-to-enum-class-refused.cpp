enum class E { a, b };
int now(int x) { return x; }
template <class T> E f(T w) { E e = w; return e; }
template <class T> E g(T w) { return now(w); }
int main() { return static_cast<int>(f(1)) + static_cast<int>(g(1)); }
