// A reinterpret_cast the binding makes take const off, [expr.reinterpret.cast]/2.
struct Pair { short a, b; };
struct Word { int w; };
template <class To, class From> To *as(From *p) { return reinterpret_cast<To *>(p); }

int main() {
    const Pair p = {1, 2};
    return as<const Word>(&p)->w == 0 || as<Word>(&p)->w == 0;
}
