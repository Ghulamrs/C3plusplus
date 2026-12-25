template <long long N> struct S {
    enum K { A = N, B = 0xFFFFFFFFFFFFFFFFull };
    int f() { return sizeof(K); }
};
int main() { S<1> a; S<-1> b; return a.f() + b.f(); }
