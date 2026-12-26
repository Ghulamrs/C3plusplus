// A member initialiser the binding makes ill-formed: `T at = N;` with T a pointer, [dcl.init]/17.
template <class T, int N> struct Slot { T at = N; int n; Slot() : n(1) {} };

int main() {
    Slot<int *, 3> s;
    return s.n;
}
