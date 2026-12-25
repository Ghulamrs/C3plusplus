// ill-formed twin of template-subst-bound-own-enumerator: the enumerator's value under one binding makes the bound negative.
template <int N> struct R { enum { k = N - 2 }; int a[k]; };
R<4> ok; R<1> bad;
