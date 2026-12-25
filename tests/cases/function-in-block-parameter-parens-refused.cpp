// `T t(int(k));` declares a function t(int k) ([dcl.ambig.res]/1), which has no member v.
struct T { int v; T(int k) : v(k) {} };
int main() {
    int k = 5;
    T t(int(k));
    return t.v;
}
