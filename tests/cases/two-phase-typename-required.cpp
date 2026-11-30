// [temp.res]/3: `T::type x;` declares only with `typename` in front, and a template never
// instantiated is refused for it at its definition (R4-e2, beside p150 dt08).
template <class T> void f() { T::type x; (void)x; }
int main() { return 0; }
