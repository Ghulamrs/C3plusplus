// In a const member function the array's elements are const, and `Coin *` takes no pointer to them.
struct Coin { int cents; Coin() : cents(0) {} };
template <class T, int N>
class Purse {
    T items_[N];
public:
    class iterator {
        T *p_;
    public:
        explicit iterator(T *p) : p_(p) {}
    };
    iterator begin() const { return iterator(items_); }
};
int main() {
    Purse<Coin, 4> coins;
    coins.begin();
    return 0;
}
