// A member body that reads sizeof(T) beside a static its class folds from sizeof(T): made from the read, sizeof folded again under
// each binding.
#include <stdio.h>
#include <stdlib.h>

struct Wide { char c[40]; };

template <class T> class Chunks {
public:
    Chunks() : at_(0), used_(0) {}
    ~Chunks() { for (size_t i = 0; i < used_; i++) free(chunk_[i]); }
    T *slot() {
        if (at_ % per == 0) chunk_[used_++] = static_cast<T *>(malloc(per * sizeof(T)));
        T *p = chunk_[used_ - 1] + at_ % per;
        at_++;
        return p;
    }
    size_t bytes() const { return used_ * per * sizeof(T); }
    size_t pointers() const { return sizeof(T *) * used_; }

private:
    static const size_t per = sizeof(T) < 32 ? 64 / sizeof(T) : 2;
    T *chunk_[16];
    size_t at_, used_;
};

int main() {
    Chunks<int> a;
    Chunks<Wide> b;
    for (int i = 0; i < 20; i++) *a.slot() = i;
    for (int i = 0; i < 5; i++) b.slot()->c[0] = static_cast<char>('a' + i);
    printf("%d %d %d %d\n", static_cast<int>(a.bytes()), static_cast<int>(b.bytes()),
           static_cast<int>(a.pointers()), static_cast<int>(b.pointers()));
    return 0;
}
