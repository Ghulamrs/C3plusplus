// The pack's own argument still has to be one the callee takes: the trailing return type changes nothing there.
static int add(int a, int b) { return a + b; }
template <class F, class... A> auto call(F f, A &&... a) -> int { return f(a...); }
int main() { return call(add, 1); }
