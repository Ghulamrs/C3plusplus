// The condition false for the one argument there is: no specialization is left to call.
template <bool B, class T> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> struct IsPtr { static const bool value = false; };
template <class T> struct IsPtr<T *> { static const bool value = true; };
template <class T> typename enable_if<IsPtr<T>::value, int>::type kind(T p) { return *p; }
int main() { return kind(3); }
