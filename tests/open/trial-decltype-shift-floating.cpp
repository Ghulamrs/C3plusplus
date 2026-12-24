// A floating shift count.
template <class T> decltype(1 << T()) f(T) { return 0; }
int main() { return f(2.5); }
