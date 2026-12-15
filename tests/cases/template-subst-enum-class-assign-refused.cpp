enum class E { a = 3, b = 5 };
template <class T> int sw(T i) { T d = T(); d = 2; return (int)d + (int)i; }
int main() { return sw(E::a); }
