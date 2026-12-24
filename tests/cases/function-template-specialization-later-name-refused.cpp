template <class T> int f(T) { return 1; }
template <> int f<int>(int x) { return later(x); }
int later(int) { return 2; }
int main() { return f(1); }
