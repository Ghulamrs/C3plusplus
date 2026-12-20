#include <cstdio>

template <class C> bool holds(const C *wanted, C c) {
    for (int i = 0; wanted[i] != 0; i++)
        if (wanted[i] == c) return true;
    return false;
}

template <class C> struct Text {
    C buf[16];
    int len;
    const C *p() const { return buf; }
    int lastOf(const C *wanted) const {
        for (int i = len; i-- > 0; )
            if (holds(wanted, p()[i])) return i;
        return -1;
    }
};

int main() {
    Text<char> t = { "a/b\\c.txt", 9 };
    const int slash = t.lastOf("/\\");
    std::printf("%d %d\n", slash, t.lastOf("z"));
    return 0;
}
