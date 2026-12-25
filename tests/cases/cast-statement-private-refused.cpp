// `T(k), s++;` builds a T, and T's constructor from int is private.
class T { T(int) {} public: T() {} };
int main() {
    int k = 5, s = 0;
    T(k), s++;
    return s;
}
