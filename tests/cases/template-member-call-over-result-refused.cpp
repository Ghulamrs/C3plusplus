// A result with a destructor given to a reference that is not const, [dcl.init.ref]/5.
template <class T> struct Seq {
    T v;
    explicit Seq(T x) : v(x) {}
    ~Seq() {}
    Seq part(int by) const { return Seq(v + by); }
    int compare(Seq &o) const { return v < o.v; }
    int both(const Seq &o, int by) const { return part(by).compare(o.part(by)); }
};
int main() { Seq<int> a(1), b(2); return a.both(b, 1); }
