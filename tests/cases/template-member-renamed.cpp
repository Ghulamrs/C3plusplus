// A member function defined with its own names for the class's parameters: `template <class U, int M> U S<U, M>::get()` is the
// member of `template <class T, int N> struct S` ([temp.class]/3); the class's names mean there what they mean outside.
#include <cstdio>
typedef short T;
template <class T, int N> struct S {
    T v;
    T get() const;
    T get(int by) const;
    static int bytes();
    int calls(T a);
    struct In { int size() const; };
};
template <class U, int M> U S<U, M>::get() const { U r = v; return static_cast<U>(r + M); }
template <class U, int M> U S<U, M>::get(int by) const { return static_cast<U>(v * by); }
template <class T, int N> int S<T, N>::calls(T a) { return get(2) + a + N; }
template <class V, int K> int S<V, K>::bytes() { return sizeof(T) * 10 + sizeof(V) + K; }
template <class A, class B> struct Two { static int f(); };
template <class B, class A> int Two<B, A>::f() { return sizeof(B) * 10 + sizeof(A); }
int main() {
    S<int, 3> s = { 4 };
    S<char, 1> c = { 5 };
    std::printf("%d %d %d\n", s.get(), s.get(3), s.calls(1));
    std::printf("%d %d %d\n", c.get(), c.get(2), c.calls(2));
    std::printf("%d %d %d\n", S<int, 3>::bytes(), S<char, 1>::bytes(), Two<char, int>::f());
    return 0;
}
