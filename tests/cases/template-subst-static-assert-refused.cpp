// cx-rvT: a `static_assert` over the parameters in a body made from the read is folded under each binding ([dcl.dcl]/4).
template <class T> int f(T v) { static_assert(sizeof(T) < 4, "small"); return v; }
int main() { return f('a') + f(1); }
