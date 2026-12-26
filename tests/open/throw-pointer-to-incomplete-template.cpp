// [except.throw]/3: the exception object is a pointer to an incomplete class other than void - taken, in a template.
struct U;
template <class T> void f(T p) { throw p; }
int main() { U *u = 0; try { f(u); } catch (...) { } return 0; }
