// cx-m87an: M is one more than L, 128 under the binding, which `signed char` cannot hold ([dcl.enum]/5): refused where the
// enumerator stands, as a written `M = 128` is.
template <class T> int f(T) { enum S : signed char { L = sizeof(T) * 127, M }; return M; }

int main() { return f('a') != 0 ? 0 : 1; }
