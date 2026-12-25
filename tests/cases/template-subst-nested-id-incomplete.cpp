// ill-formed twin of template-subst-nested-id-member: a nested class's member of an id no definition completes.
template <class E> struct Cell; 
template <class K> struct M { struct In { Cell<K> held; int g() const { return 1; } }; int f() { In i; return i.g(); } };
int main() { M<int> m; return m.f(); }
