// The ill-formed twin of template-operator-result-destroyed: `c = a + b` in a template, the operator's result a class whose
// destructor is private - its temporary cannot be destroyed where the full expression ends ([class.dtor]/11).
class Sealed {
    int v_;
    ~Sealed();

public:
    Sealed(int v);
    Sealed(const Sealed &o);
    Sealed &operator=(const Sealed &o);
    Sealed operator+(const Sealed &o) const;
    static Sealed *make(int v);
    int value() const;
};
Sealed::Sealed(int v) : v_(v) {}
Sealed::Sealed(const Sealed &o) : v_(o.v_) {}
Sealed::~Sealed() {}
Sealed &Sealed::operator=(const Sealed &o) {
    v_ = o.v_;
    return *this;
}
Sealed Sealed::operator+(const Sealed &o) const { return Sealed(v_ + o.v_); }
Sealed *Sealed::make(int v) { return new Sealed(v); }
int Sealed::value() const { return v_; }

template <class T>
void add(T &c, const T &a, const T &b) {
    c = a + b;
}

int main() {
    Sealed *a = Sealed::make(1), *b = Sealed::make(2), *c = Sealed::make(0);
    add(*c, *a, *b);
    return c->value();
}
