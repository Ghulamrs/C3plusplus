template <class T> int f(T) { return 1; }
template <> int f<int>(int x) { return f('c') + x; }
template <> int f<char>(char) { return 2; }
int main() { return f(1); }
