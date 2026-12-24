template <class T> int f(T) { return 1; }
template <> int f<int>(int x) { T t = x; return t; }
int main() { return f(1); }
