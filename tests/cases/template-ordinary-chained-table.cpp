// A string-keyed hash table with chaining: insert, look up, overwrite, erase, grow, and a visit of every entry.
#include <cstdio>
#include <string>

template <class V>
class Table {
    struct Entry {
        std::string key;
        V value;
        Entry *next;
        Entry(const std::string &k, const V &v, Entry *n) : key(k), value(v), next(n) {}
    };
    Entry **buckets_;
    unsigned nbuckets_;
    unsigned size_;

    Table(const Table &);
    Table &operator=(const Table &);

    static unsigned hash(const std::string &s) {
        unsigned h = 5381;
        for (unsigned i = 0; i < s.size(); ++i)
            h = h * 33 + static_cast<unsigned char>(s[i]);
        return h;
    }
    Entry *locate(const std::string &k) const {
        for (Entry *e = buckets_[hash(k) % nbuckets_]; e; e = e->next)
            if (e->key == k)
                return e;
        return 0;
    }
    void grow() {
        unsigned n = nbuckets_ * 2;
        Entry **fresh = new Entry *[n];
        for (unsigned i = 0; i < n; ++i)
            fresh[i] = 0;
        for (unsigned i = 0; i < nbuckets_; ++i)
            while (buckets_[i]) {
                Entry *e = buckets_[i];
                buckets_[i] = e->next;
                unsigned at = hash(e->key) % n;
                e->next = fresh[at];
                fresh[at] = e;
            }
        delete[] buckets_;
        buckets_ = fresh;
        nbuckets_ = n;
    }

public:
    Table() : buckets_(new Entry *[4]), nbuckets_(4), size_(0) {
        for (unsigned i = 0; i < nbuckets_; ++i)
            buckets_[i] = 0;
    }
    ~Table() {
        for (unsigned i = 0; i < nbuckets_; ++i)
            while (buckets_[i]) {
                Entry *e = buckets_[i];
                buckets_[i] = e->next;
                delete e;
            }
        delete[] buckets_;
    }
    unsigned size() const { return size_; }
    unsigned buckets() const { return nbuckets_; }
    bool has(const std::string &k) const { return locate(k) != 0; }
    V *find(const std::string &k) {
        Entry *e = locate(k);
        return e ? &e->value : 0;
    }
    V &operator[](const std::string &k) {
        Entry *e = locate(k);
        if (e)
            return e->value;
        if (size_ == nbuckets_ * 2)
            grow();
        unsigned at = hash(k) % nbuckets_;
        buckets_[at] = new Entry(k, V(), buckets_[at]);
        ++size_;
        return buckets_[at]->value;
    }
    bool erase(const std::string &k) {
        Entry **link = &buckets_[hash(k) % nbuckets_];
        while (*link) {
            if ((*link)->key == k) {
                Entry *dead = *link;
                *link = dead->next;
                delete dead;
                --size_;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }
    template <class F>
    void each(F &f) const {
        for (unsigned i = 0; i < nbuckets_; ++i)
            for (Entry *e = buckets_[i]; e; e = e->next)
                f(e->key, e->value);
    }
};

struct Stock {
    int count;
    int price;
    Stock() : count(0), price(0) {}
    Stock(int c, int p) : count(c), price(p) {}
};

struct Total {
    int sum;
    unsigned longest;
    Total() : sum(0), longest(0) {}
    void operator()(const std::string &k, int v) {
        sum += v;
        if (k.size() > longest)
            longest = static_cast<unsigned>(k.size());
    }
    void operator()(const std::string &k, const Stock &s) {
        sum += s.count * s.price;
        if (k.size() > longest)
            longest = static_cast<unsigned>(k.size());
    }
};

int main() {
    Table<int> words;
    const char *text[] = {"the", "quick", "brown", "fox", "jumps", "over", "the", "lazy", "dog", "and", "the", "fox", "sleeps"};
    for (unsigned i = 0; i < sizeof text / sizeof text[0]; ++i)
        ++words[text[i]];
    std::printf("%u words in %u buckets\n", words.size(), words.buckets());
    std::printf("the %d, fox %d, dog %d\n", words["the"], words["fox"], words["dog"]);
    bool erased = words.erase("fox");
    bool again = words.erase("fox");
    std::printf("cat: %d, erased fox: %d, again: %d\n", words.has("cat") ? 1 : 0, erased ? 1 : 0, again ? 1 : 0);
    Total t;
    words.each(t);
    std::printf("%u left, counts sum to %d, longest key %u\n", words.size(), t.sum, t.longest);

    Table<Stock> shop;
    shop["apples"] = Stock(12, 30);
    shop["pears"] = Stock(5, 45);
    shop["quinces"] = Stock(1, 250);
    shop["apples"].count += 8;
    if (Stock *s = shop.find("pears"))
        s->price = 50;
    std::printf("apples %d at %d; plums: %s\n", shop["apples"].count, shop["apples"].price, shop.find("plums") ? "yes" : "no");
    Total worth;
    shop.each(worth);
    std::printf("%u kinds worth %d, longest key %u\n", shop.size(), worth.sum, worth.longest);
    return 0;
}
