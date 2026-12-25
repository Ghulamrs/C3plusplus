// ill-formed twin of template-subst-enum-beside-template: an integer is no enumeration of the class's ([conv]), in a member template's call.
template <int N> struct G { enum Mode { Off, On = N }; template <class U> int with(U u, Mode m) const { return m; } };
int main() { G<4> g; return g.with(1, 4); }
