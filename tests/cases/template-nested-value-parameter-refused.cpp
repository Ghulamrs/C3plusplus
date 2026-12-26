// A nested class's `case` over the value parameter, one its switch holds already under the binding.
template <class T, int N> struct Ring {
    struct Step { int kind(int k) const { switch (k) { case 3: return 1; case N: return 2; } return 0; } };
    int kind(int k) const { return Step().kind(k); }
};
int main() { Ring<int, 4> a; Ring<int, 3> b; return a.kind(1) + b.kind(1); }
