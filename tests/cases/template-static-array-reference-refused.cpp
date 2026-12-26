// [dcl.array]/1: a class template's static array over a parameter bound to a reference is an array of references, which there is none of.
template <class T, int N> struct Ring { static T held[N]; int used; };
int main() { Ring<int &, 2> r; r.used = 0; return r.used; }
