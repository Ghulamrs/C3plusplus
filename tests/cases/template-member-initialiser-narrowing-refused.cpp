// A braced member initialiser the binding makes narrow: `char at{N};` with N past a char, [dcl.init.list]/7.
template <class T, int N> struct Slot { T at{N}; int n; Slot() : n(1) {} };

int main() {
    Slot<int, 300> wide;
    Slot<char, 300> s;
    return s.n + wide.n;
}
