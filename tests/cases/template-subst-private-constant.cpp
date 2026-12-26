// [class.access]/4: a function template that is no friend names a class template's private constant through a typedef of the class
// over its own parameter: ill-formed at the instantiation, made from the read as replayed.
template <class T> struct Meter {
    int count;
    Meter() : count(limit) {}
private:
    static const int limit = 4;
};
template <class T> int most() {
    typedef Meter<T> X;
    int x = X::limit;
    return x;
}
int main() { return most<int>(); }
