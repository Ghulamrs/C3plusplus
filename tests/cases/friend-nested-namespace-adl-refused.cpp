// [basic.lookup.argdep]/2: a member class reaches the innermost namespace around its outermost class and no other -
// a namespace inside that one is not associated, so `deep` is not found.
namespace n {
class C {
public:
    class In {
        int w;
    public:
        In(int x) : w(x) {}
        friend int inner(const In &i) { return i.w; }
    };
};
namespace sub {
int deep(const C::In &i) { return inner(i); }
}
}

int main() {
    n::C::In i(2);
    return deep(i);
}
