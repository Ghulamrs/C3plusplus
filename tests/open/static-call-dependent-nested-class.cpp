// [expr.ref], [class.static]/2: a static member function of a class nested in a dependent one, called by its qualified name over a typedef of
// the outer class, `Q::Side::length()`. Refused here ("no member called"), in both modes; over `typedef typename Q::Side S;` it is taken.
extern "C" int printf(const char *, ...);
template <class T> struct Ring { struct Side { static int length() { return static_cast<int>(sizeof(T)); } }; };
template <class T> int show() { typedef Ring<T> Q; return Q::Side::length(); }
int main() {
    printf("%d\n", show<int>());
    return 0;
}
