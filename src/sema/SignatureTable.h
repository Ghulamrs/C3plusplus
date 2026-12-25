#ifndef CXX1_SIGNATURETABLE_H
#define CXX1_SIGNATURETABLE_H

#include "Entities.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

namespace sema {

// The functions declared, in order. **A record never moves**: a `const Signature *` or `&` holds while others are declared,
// as a vector's would not where the declaration made it grow. Blocks of `block` records, each reserved whole.
class SignatureTable {
public:
    class const_iterator {
    public:
        const_iterator(const SignatureTable *t, std::size_t i) : t_(t), i_(i) {}
        const Signature &operator*() const { return (*t_)[i_]; }
        const_iterator &operator++() { i_++; return *this; }
        bool operator!=(const const_iterator &o) const { return i_ != o.i_; }

    private:
        const SignatureTable *t_;
        std::size_t i_;
    };

    std::size_t size() const { return size_; }
    Signature &operator[](std::size_t i) { return (*blocks_[i / block])[i % block]; }
    const Signature &operator[](std::size_t i) const { return (*blocks_[i / block])[i % block]; }
    Signature &back() { return (*this)[size_ - 1]; }
    const Signature &back() const { return (*this)[size_ - 1]; }
    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, size_); }

    void push_back(const Signature &s);
    void cutTo(std::size_t n);     // the first `n` stay
    std::vector<Signature> from(std::size_t n) const;     // copies of the records after the first `n`
    std::size_t indexOf(const Signature *s) const;     // of a record of this table

private:
    static const std::size_t block = 256;
    std::vector<std::unique_ptr<std::vector<Signature> > > blocks_;
    std::size_t size_ = 0;
};

}

#endif
