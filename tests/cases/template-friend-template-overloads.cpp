// Function templates of one name, each befriended by its own signature; the definitions rename the parameters.
#include <cstdio>

namespace bank {

template <class T>
class Account {
    T balance_;
    int moves_;

    template <class U> friend U total(const Account<U> &);
    template <class U> friend U total(const Account<U> &, const Account<U> &);
    template <class U, class V> friend void transfer(Account<U> &from, Account<V> &to, U amount);
    template <class U> friend int moves(const Account<U> &account);

public:
    explicit Account(T opening);
};

template <class T>
Account<T>::Account(T opening) : balance_(opening), moves_(0) {}

template <class V>
V total(const Account<V> &a) {
    return a.balance_;
}

template <class V>
V total(const bank::Account<V> &a, const bank::Account<V> &b) {
    return a.balance_ + b.balance_;
}

template <class A, class B>
void transfer(Account<A> &from, Account<B> &to, A amount) {
    from.balance_ = from.balance_ - amount;
    to.balance_ = to.balance_ + static_cast<B>(amount);
    ++from.moves_;
    ++to.moves_;
}

template <class W>
int moves(const Account<W> &a) {
    return a.moves_;
}

}

int main() {
    bank::Account<int> a(100);
    bank::Account<int> b(40);
    bank::Account<double> c(2.5);
    transfer(a, b, 30);
    transfer(a, c, 5);
    std::printf("%d %d %.1f\n", total(a), total(a, b), total(c));
    std::printf("%d %d %d\n", moves(a), moves(b), moves(c));
    return 0;
}
