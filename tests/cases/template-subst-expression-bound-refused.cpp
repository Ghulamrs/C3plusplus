// A bound the binding folds to zero, in a typedef nothing uses.
template <int N> int f() { typedef char Row[N - 1]; return 0; }
int main() { return f<2>() + f<1>(); }
