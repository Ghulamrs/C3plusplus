// [except.throw]/5: the copy constructor of a thrown class is private - taken, in a template; only the link fails.
class N { N(const N &); public: N() {} };
template <class T> void f(const T &r) { throw r; }
int main() { N n; try { f(n); } catch (...) { } return 0; }
