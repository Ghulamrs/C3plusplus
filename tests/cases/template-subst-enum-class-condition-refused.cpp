enum class E { a = 3, b = 5 };
template <class T> int f(T w) { if (w) return 1; return 0; }
template <class T> int g(T w) { return w ? 1 : 0; }
int main() { return f(E::a) + g(E::b); }
