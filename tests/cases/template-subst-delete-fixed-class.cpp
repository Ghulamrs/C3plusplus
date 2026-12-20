#include <cstdio>

static int gone = 0;

struct Body {
    virtual ~Body() { gone++; }
    virtual int run() = 0;
};

struct Seven : Body {
    int run() { return 7; }
};

template <class T> struct Owner {
    Body *b_;
    T tag_;
    Owner(Body *b, T tag) : b_(b), tag_(tag) {}
    T drop() {
        delete b_;
        b_ = 0;
        return tag_;
    }
};

int main() {
    Owner<int> a(new Seven, 1);
    Owner<char> c(new Seven, 2);
    const int ran = a.b_->run() + c.b_->run();
    const int v = a.drop() + c.drop();
    std::printf("%d %d %d\n", ran, v, gone);
    return 0;
}
