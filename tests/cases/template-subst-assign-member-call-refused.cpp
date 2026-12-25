// The same assignment where the class's copy assignment is deleted: refused under the binding, whichever road makes the body.
struct Fixed { int v; Fixed &operator=(const Fixed &) = delete; };
template <class T> class Ring {
    T slots_[4];
public:
    Ring() : slots_() {}
    const T &peek(int i) const { return slots_[i]; }
    void copyTo(T *out) const { for (int i = 0; i < 4; i++) out[i] = peek(i); }
};
int main() { Ring<Fixed> r; Fixed out[4]; r.copyTo(out); return 0; }
