// A class template's `new T[n]` and `new T[n]()` of a class: each element built in order by its default constructor and the
// array freed by `delete[]`; an element that throws has those built destroyed, last first, and the storage given back (the ledger).
#include "lifetime.h"
#include <cstdio>

class Slot {
    int id_;

public:
    Slot();
    ~Slot();
    int id() const;
};
static int slotsMade = 0, slotLimit = 1000;
Slot::Slot() : id_(slotsMade) {
    if (slotsMade == slotLimit) throw slotsMade;
    ++slotsMade;
    lfBuilt(this, "Slot");
}
Slot::~Slot() {
    lfGone(this, "Slot");
    std::printf("  slot %d gone\n", id_);
}
int Slot::id() const { return id_; }

struct Money {
    int units, cents;
    Money();
};
Money::Money() : units(7), cents(50) {}

template <class T>
class Ring {
    T *slots_;
    int room_;

    Ring(const Ring &);
    Ring &operator=(const Ring &);

public:
    explicit Ring(int room) : slots_(new T[room]), room_(room) {}
    ~Ring() { delete[] slots_; }

    T &at(int i) { return slots_[i % room_]; }
    int room() const { return room_; }

    void resize(int room) {
        T *fresh = new T[room]();
        delete[] slots_;
        slots_ = fresh;
        room_ = room;
    }
};

template <class T>
T *spare(int n) {
    return new T[n];
}

template <class T>
void release(T *p) {
    delete[] p;
}

int main() {
    lfWatch();
    {
        Ring<Slot> r(3);
        std::printf("ring of %d: %d %d %d\n", r.room(), r.at(0).id(), r.at(1).id(), r.at(2).id());
        r.resize(2);
        std::printf("resized to %d: %d %d\n", r.room(), r.at(0).id(), r.at(1).id());
        Ring<Money> m(2);
        std::printf("money %d.%d and %d.%d\n", m.at(0).units, m.at(0).cents, m.at(1).units, m.at(1).cents);
        m.resize(4);
        std::printf("money of %d: %d.%d\n", m.room(), m.at(3).units, m.at(3).cents);
        Ring<int> n(2);
        n.at(0) = 4;
        n.at(1) = 9;
        std::printf("ints %d %d\n", n.at(0), n.at(1));
        n.resize(3);
        std::printf("ints of %d: %d %d %d\n", n.room(), n.at(0), n.at(1), n.at(2));
    }
    Slot *s = spare<Slot>(2);
    std::printf("spare %d %d\n", s[0].id(), s[1].id());
    release(s);
    Money *c = spare<Money>(3);
    std::printf("spare money %d.%d\n", c[2].units, c[2].cents);
    release(c);

    slotLimit = slotsMade + 2;
    try {     // the third of four throws in the constructor's `new T[room]`: the two built are destroyed, last first
        Ring<Slot> r(4);
        std::printf("not reached %d\n", r.room());
    } catch (int e) {
        std::printf("element %d threw\n", e);
    }
    slotLimit = 1000;
    {
        Ring<Slot> r(2);
        slotLimit = slotsMade + 1;
        try {     // the second of three throws in `new T[room]()`: the ring keeps the array it had
            r.resize(3);
            std::printf("not reached %d\n", r.room());
        } catch (int e) {
            std::printf("element %d threw in resize, ring of %d: %d %d\n", e, r.room(), r.at(0).id(), r.at(1).id());
        }
        slotLimit = 1000;
    }
    slotLimit = slotsMade;
    try {     // the first throws: nothing to destroy
        Slot *none = spare<Slot>(2);
        std::printf("not reached %d\n", none[0].id());
    } catch (int e) {
        std::printf("element %d threw in spare\n", e);
    }
    slotLimit = 1000;
    return 0;
}
