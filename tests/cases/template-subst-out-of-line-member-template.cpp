#include <cstdio>

struct Elems {
    int n;
    int first;
};

struct Copier {
    int bias;
    template <class Record> void copyElems(const Record &r, Elems &out) const;
    template <class Record> static int weight(const Record &r);
};

template <class Record> void Copier::copyElems(const Record &r, Elems &out) const {
    out.n = r.n + bias;
    out.first = r.first;
}

template <class Record> int Copier::weight(const Record &r) {
    return r.n * 10 + r.first;
}

struct RawElems {
    int n;
    int first;
};

int main() {
    Copier c;
    c.bias = 4;
    RawElems raw;
    raw.n = 3;
    raw.first = 7;
    Elems e;
    c.copyElems(raw, e);
    std::printf("%d %d %d\n", e.n, e.first, Copier::weight(raw));
    return 0;
}
