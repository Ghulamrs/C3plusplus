// cx-mend10: a static_assert over a const local made from sizeof(T) is folded under each binding ([dcl.dcl]/4).
template <class T> int f(T) { const int k = sizeof(T); static_assert(k < 4, "small"); return k; }
int main() { return f('a') + f(1); }
