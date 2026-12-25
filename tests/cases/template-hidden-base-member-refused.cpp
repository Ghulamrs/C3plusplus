// `Count::uses` in a class template's member, where the class one instance derives from has no Count in it.
struct Count { int uses; };
struct Other { int uses; };
template <class T> struct Counted : T { int total() const { return Count::uses; } };
int main() {
    Counted<Count> a;
    Counted<Other> b;
    a.uses = b.uses = 1;
    return a.total() + b.total();
}
