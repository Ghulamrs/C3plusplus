// A registry of named settings, each new one starting from its type's default: the list's head assigned a new node
// built over a temporary, in an if, a loop and a function's last statement.
#include <cstdio>
#include <cstring>

template <class V>
class Registry {
    struct Item {
        const char *name;
        V value;
        Item *next;
        Item(const char *n, const V &v, Item *x) : name(n), value(v), next(x) {}
    };
    Item *head_;
    Item *last_;
    unsigned count_;

    Registry(const Registry &);
    Registry &operator=(const Registry &);

    Item *find(const char *name) const {
        for (Item *i = head_; i; i = i->next)
            if (std::strcmp(i->name, name) == 0)
                return i;
        return 0;
    }

public:
    Registry() : head_(0), last_(0), count_(0) {}
    ~Registry() {
        while (head_) {
            Item *dead = head_;
            head_ = head_->next;
            delete dead;
        }
    }
    unsigned count() const { return count_; }
    V &at(const char *name) {
        Item *i = find(name);
        if (i)
            return i->value;
        head_ = new Item(name, V(), head_);
        if (!last_)
            last_ = head_;
        ++count_;
        return head_->value;
    }
    void append(const char *name) {
        Item *fresh = 0;
        fresh = new Item(name, V(), 0);
        if (last_)
            last_->next = fresh;
        else
            head_ = fresh;
        last_ = fresh;
        ++count_;
    }
    void fill(const char *const *names, unsigned n) {
        for (unsigned k = 0; k < n; ++k)
            if (!find(names[k]))
                head_ = new Item(names[k], V(), head_), ++count_;
    }
    template <class F>
    void each(F &f) const {
        for (Item *i = head_; i; i = i->next)
            f(i->name, i->value);
    }
};

struct Colour {
    int r, g, b;
    Colour() : r(0), g(0), b(0) {}
    Colour(int x, int y, int z) : r(x), g(y), b(z) {}
};

struct Show {
    void operator()(const char *n, int v) { std::printf("  %s = %d\n", n, v); }
    void operator()(const char *n, const Colour &c) { std::printf("  %s = #%02x%02x%02x\n", n, c.r, c.g, c.b); }
    void operator()(const char *n, double d) { std::printf("  %s = %.2f\n", n, d); }
};

int main() {
    Show show;
    Registry<int> sizes;
    sizes.at("width") = 80;
    sizes.at("height") = 24;
    sizes.at("width") += 40;
    sizes.append("tab");
    const char *more[] = {"margin", "width", "indent"};
    sizes.fill(more, 3);
    std::printf("%u sizes\n", sizes.count());
    sizes.each(show);

    Registry<Colour> colours;
    colours.at("ink") = Colour(16, 32, 48);
    colours.at("paper");
    colours.append("rule");
    colours.at("paper").g = 255;
    std::printf("%u colours\n", colours.count());
    colours.each(show);

    Registry<double> rates;
    rates.at("zoom") = 1.25;
    rates.append("blink");
    std::printf("%u rates\n", rates.count());
    rates.each(show);
    return 0;
}
