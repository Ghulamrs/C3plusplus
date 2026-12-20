enum class E { a = 3, b = 5 };
template <class T> int f(T w) { return !w; }
template <class T> int g(T w) { while (!w) return 1; return 0; }
int main() { return f(E::a) + g(E::b); }
