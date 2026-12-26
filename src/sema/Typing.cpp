// sema::Typer - see Typing.h.

#include "Typing.h"
#include "../parser/Parser.h"
#include "../Source.h"

#include <cstdio>
#include <cstdlib>
#include <map>

namespace sema {

TypedId TypedTree::add(syntax::NodeId syn, const Type *type, const std::vector<TypedId> &children, syntax::NodeId decl) {
    TypedNode n;
    n.syntax = syn;
    n.decl = decl;
    n.type = type;
    n.first = static_cast<std::uint32_t>(children_.size());
    n.count = static_cast<std::uint32_t>(children.size());
    n.resolved = 0;
    n.category = ValueCategory::Unknown;
    n.literal = 0;
    n.initForm = 0;
    n.forParts = 0;
    n.bounds = 0;
    children_.insert(children_.end(), children.begin(), children.end());
    nodes_.push_back(n);
    return TypedId(static_cast<std::uint32_t>(nodes_.size() - 1));
}

void TypedTree::setResolution(TypedId id, const Resolution &r) {
    nodes_[id.v].resolved = static_cast<std::uint32_t>(resolutions_.size());
    resolutions_.push_back(r);
}

void TypedTree::setCast(TypedId id, TypeId to, ValueCategory is) {
    nodes_[id.v].castType = to;
    nodes_[id.v].category = is;
}

void TypedTree::setFolded(TypedId id, long long value, TypeId type) {
    nodes_[id.v].folded.value = value;
    nodes_[id.v].folded.type = type;
    nodes_[id.v].folded.has = true;
}

void TypedTree::setLiteral(TypedId id, const Token &token, const std::string &label) {
    nodes_[id.v].literal = static_cast<std::uint32_t>(literals_.size());
    literals_.push_back(token);
    labels_.push_back(label);
}

TypedId Typer::typeFunction(syntax::NodeId fn) {
    scopes_.clear();
    return node(fn);
}

static bool isExpression(syntax::Kind k) {
    return k < syntax::Kind::Block;     // the expression kinds come first in syntax::Kind
}

static bool opensScope(syntax::Kind k) {
    return k == syntax::Kind::Function || k == syntax::Kind::Block || k == syntax::Kind::For ||
           k == syntax::Kind::If || k == syntax::Kind::While || k == syntax::Kind::Switch ||
           k == syntax::Kind::Catch;
}

TypedId Typer::node(syntax::NodeId id) {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node &n = st.node(id);
    const bool scoped = opensScope(n.kind);
    if (scoped) scopes_.push_back(std::unordered_map<std::string, Declared>());
    const auto dv = n.kind == syntax::Kind::Var ? p_.declaredTypes_.find(id.v) : p_.declaredTypes_.end();
    TypeId declared = dv != p_.declaredTypes_.end() ? bound(TypeTable::id(dv->second)) : TypeId();
    if (declared.valid() && p_.dependentType(p_.types_.type(declared)) && autoType(p_, binding_, id) != nullptr) declared = TypeTable::id(autoType(p_, binding_, id));
    // A variable is in scope from its declarator on, its own initialiser included - [basic.scope.pdecl]/1.
    if (n.kind == syntax::Kind::Var && !scopes_.empty()) {
        const std::string &text = st.text(id);
        const std::string::size_type space = text.rfind(' ');
        if (declared.valid() && space != std::string::npos) {
            const Declared d = { p_.types_.type(declared), id };
            scopes_.back()[text.substr(space + 1)] = d;
        }
    }
    // A declarator's written bounds come first among its parts (varBounds_), the initialiser's items after them.
    if (n.kind == syntax::Kind::Var && p_.declaredTypes_.count(id.v) != 0) {
        const auto b = p_.varBounds_.find(id.v);
        const TypeId read = TypeTable::id(p_.declaredTypes_.at(id.v));     // a bound over an expression: the braces of the type it makes
        expectBraces(id, declared.valid() && TypeTable::overBound(p_.types_.type(read)) ? declared : read,
                     b == p_.varBounds_.end() ? 0u : static_cast<std::uint32_t>(b->second));
    }
    if (n.kind == syntax::Kind::Call) expectArguments(id);
    if (n.kind == syntax::Kind::Other && braced_.count(id.v) != 0) expectBraces(id, braced_.at(id.v));
    std::vector<TypedId> kids;
    std::vector<const Type *> parts;
    for (std::uint32_t i = 0; i < n.count; i++) {
        // A lambda's call operator is a function of its own, typed by the census from its own node and not from here.
        if (n.kind == syntax::Kind::Lambda && st.node(st.child(id, i)).kind == syntax::Kind::Function) continue;
        const syntax::NodeId c = st.child(id, i);
        // A default argument is read in its declaration's scope, where no local of the calling function is seen.
        std::vector<std::unordered_map<std::string, Declared> > outer;
        const bool dflt = (n.kind == syntax::Kind::Call || n.kind == syntax::Kind::Var) && p_.defaultArgNodes_.count(c.v) != 0;
        if (dflt) outer.swap(scopes_);
        const TypedId k = node(c);
        if (dflt) scopes_.swap(outer);
        kids.push_back(k);
        parts.push_back(tree_.node(k).type);
    }
    if (n.kind == syntax::Kind::Lambda) closureSources(id);
    syntax::NodeId decl;
    const Type *type = n.kind == syntax::Kind::Name ? named(id, &decl)
                     : isExpression(n.kind) ? expression(id, parts) : nullptr;
    if (type == nullptr && isExpression(n.kind)) type = p_.types_.type(boundValue(TypeTable::id(recordedValue(id))));
    if ((type == nullptr || p_.dependentType(type)) && !binding_.empty() && p_.tmpl_.bound_.at(binding_).folds &&
        p_.tmpl_.bound_.at(binding_).values.count(id.v) != 0)     // R3 3R-d: a static, its value in long long
        type = p_.types_.get(Kind::LongLong);
    if (n.kind == syntax::Kind::New && n.count == 1 && !binding_.empty() && p_.tmpl_.bound_.at(binding_).deletes.count(id.v) != 0 &&
        p_.tmpl_.bound_.at(binding_).deletes.at(id.v).made != nullptr &&     // boundClassNew's: the class made at need, the map lacks
        !(type != nullptr && type->isPointer() && type->pointee()->unqualified() == p_.tmpl_.bound_.at(binding_).deletes.at(id.v).made))
        type = p_.types_.pointerTo(p_.tmpl_.bound_.at(binding_).deletes.at(id.v).made);
    if (!binding_.empty() && isExpression(n.kind) && type != nullptr) scopedCheck(id, TypeTable::id(type));
    // A `var` is typed as declared, its `&` kept (M3b.1, M3-IR 3.8): what the lowering sizes its alloca by.
    if (declared.valid()) type = p_.types_.type(declared);
    if (scoped) scopes_.pop_back();
    const TypedId made = tree_.add(id, type, kids, decl);
    record(id, made);
    // A cast's category is its record's (setCast); any other expression's is asked once its own record is on the node.
    if ((isExpression(n.kind) || n.kind == syntax::Kind::Name) && tree_.node(made).category == ValueCategory::Unknown)
        tree_.setCategory(made, category(id, made, kids));
    return made;
}

// [basic.lval]: the category of a typed expression. A call or an operator function's by what the function on the node's
// record returns - under a binding the one the instantiation chose; else the built-in form's, by its parts. A dependent
// operand, a class arm of `?:` and whatever is not listed are Unknown.
ValueCategory Typer::category(syntax::NodeId id, TypedId made, const std::vector<TypedId> &kids) const {
    static const std::string prvalues = " + - * / % << >> < > <= >= == != & | ^ && || ";
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Kind k = st.node(id).kind;
    const std::string &op = st.text(id);
    const Resolution &rec = tree_.resolution(made);
    if (tree_.node(made).type == nullptr) return ValueCategory::Unknown;
    if (rec.what == Resolution::Temporary) return ValueCategory::Prvalue;     // a class temporary its constructor builds
    if (rec.what == Resolution::Call && k != syntax::Kind::Name) {     // [expr.call]/10, [over.match.oper]/2
        if (!rec.type.valid() || !p_.types_.type(rec.type)->isFunction() || p_.dependentType(p_.types_.type(rec.type))) return ValueCategory::Unknown;
        const Type &ret = *p_.types_.type(rec.type)->returns();
        return !ret.isReference() ? ValueCategory::Prvalue
             : !ret.isRValueReference() || ret.referent()->isFunction() ? ValueCategory::Lvalue : ValueCategory::Xvalue;
    }
    // Each part's type, no reference or cv: `plain` where it is typed and not dependent - an operator typed with no record is built in.
    std::vector<bool> plain, pointer, array, arm;
    std::vector<ValueCategory> of;
    for (std::size_t i = 0; i < kids.size(); i++) {
        const TypedNode &part = tree_.node(kids[i]);
        const TypeId b = part.type == nullptr ? TypeId() : TypeTable::id((part.type->isReference() ? part.type->referent() : part.type)->unqualified());
        plain.push_back(b.valid() && !p_.dependentType(p_.types_.type(b)));
        pointer.push_back(plain.back() && p_.types_.type(b)->isPointer());
        array.push_back(plain.back() && p_.types_.type(b)->isArray());
        arm.push_back(plain.back() && !p_.types_.type(b)->isStructOrUnion() && !p_.types_.type(b)->isVoid());
        of.push_back(part.category);
    }
    const bool one = plain.size() == 1 && plain[0], two = plain.size() == 2 && plain[0] && plain[1];
    if (k == syntax::Kind::IntLit || k == syntax::Kind::FloatLit || k == syntax::Kind::CharLit || k == syntax::Kind::This ||
        k == syntax::Kind::New || k == syntax::Kind::Lambda)
        return ValueCategory::Prvalue;
    if (k == syntax::Kind::WordLit) return op == "true" || op == "false" || op == "nullptr" ? ValueCategory::Prvalue : ValueCategory::Unknown;
    if (k == syntax::Kind::Sizeof) return op.compare(0, 6, "sizeof") == 0 ? ValueCategory::Prvalue : ValueCategory::Unknown;
    if (k == syntax::Kind::StringLit) return ValueCategory::Lvalue;     // [expr.prim.literal]/1
    if (k == syntax::Kind::Paren && kids.size() == 1) return of[0];     // [expr.prim.paren]
    if (k == syntax::Kind::Comma) return two ? of[1] : ValueCategory::Unknown;     // [expr.comma]/1
    if (k == syntax::Kind::Name)     // [expr.prim.id]: a variable or a data member an lvalue, an enumerator a prvalue
        return rec.what == Resolution::Local || rec.what == Resolution::Global || rec.what == Resolution::Member || rec.what == Resolution::StaticMember
               ? ValueCategory::Lvalue : rec.what == Resolution::Enumerator ? ValueCategory::Prvalue : ValueCategory::Unknown;
    if (one && k == syntax::Kind::Unary) {     // [expr.unary.op]/1, [expr.pre.incr]/1
        if (op == "*") return pointer[0] ? ValueCategory::Lvalue : ValueCategory::Unknown;
        if (op == "++" || op == "--") return ValueCategory::Lvalue;
        return op == "&" || op == "-" || op == "+" || op == "!" || op == "~" ? ValueCategory::Prvalue : ValueCategory::Unknown;
    }
    if (one && k == syntax::Kind::Postfix) return op == "++" || op == "--" ? ValueCategory::Prvalue : ValueCategory::Unknown;
    if (two && k == syntax::Kind::Binary && prvalues.find(" " + op + " ") != std::string::npos) return ValueCategory::Prvalue;
    if (two && k == syntax::Kind::Assign) return ValueCategory::Lvalue;     // [expr.ass]/1
    if (two && k == syntax::Kind::Subscript)     // [expr.sub]/1: `*(p + i)`; an array's element where the array is an lvalue
        return pointer[0] || pointer[1] || (array[0] && of[0] == ValueCategory::Lvalue) ? ValueCategory::Lvalue : ValueCategory::Unknown;
    if (kids.size() == 1 && k == syntax::Kind::Member) {     // [expr.ref]/4; `p->m` is `(*p).m`, an operator->'s pointer too
        if (rec.what == Resolution::StaticMember) return ValueCategory::Lvalue;
        if (rec.what == Resolution::Enumerator) return ValueCategory::Prvalue;
        if (rec.what != Resolution::Member || !rec.type.valid()) return ValueCategory::Unknown;
        if (op.compare(0, 2, "->") == 0 || of[0] == ValueCategory::Lvalue) return ValueCategory::Lvalue;
        if (op.compare(0, 1, ".") != 0 || of[0] == ValueCategory::Unknown || p_.dependentType(p_.types_.type(rec.type))) return ValueCategory::Unknown;
        return p_.types_.type(rec.type)->isReference() ? ValueCategory::Lvalue : ValueCategory::Xvalue;
    }
    if (kids.size() == 3 && arm[1] && arm[2] && k == syntax::Kind::Conditional) {
        // [expr.cond]/4-6: two glvalues of one type and category are that; a prvalue beside a prvalue or an lvalue a prvalue
        const bool same = tree_.node(kids[1]).type == tree_.node(kids[2]).type;
        if (of[1] == of[2] && of[1] != ValueCategory::Prvalue) return same ? of[1] : ValueCategory::Unknown;
        const bool glvalue = of[1] == ValueCategory::Lvalue || of[2] == ValueCategory::Lvalue;
        const bool prvalue = of[1] == ValueCategory::Prvalue || of[2] == ValueCategory::Prvalue;
        return prvalue && (glvalue || of[1] == of[2]) ? ValueCategory::Prvalue : ValueCategory::Unknown;
    }
    if (k == syntax::Kind::Cast && kids.empty()) return ValueCategory::Prvalue;     // `T()`: [expr.type.conv]/2
    return ValueCategory::Unknown;
}

// **The parser's facts move onto the typed node** (M3b.0, M3-IR 3.8): the record as the parser made it, a cast's type
// (a reference cast's with its category), a sizeof's or a literal's folded value, and a literal's token - so the
// lowering reads the typed tree and nothing of the parser. The layout maps stay the parser's: M3's layout is its own.

Resolution::What Typer::boundWhat(const Parser &p, syntax::NodeId id, std::size_t c) {
    // `p[i].~T()` is its call on the member alone (Templates::boundDestructor), the parser's destructorCall.
    const syntax::Kind k = p.syntaxTree_.node(id).kind;     // a Binary's, Unary's or Postfix's is its operator's call (boundOperator, boundUnary)
    const bool dtor = k == syntax::Kind::Member && p.syntaxTree_.text(id).find('~') != std::string::npos;
    if (p.tmpl_.boundTemporary(c) != nullptr)     // R5-e; R5-b's `T()`, a Cast of no operand
        return k == syntax::Kind::Call || k == syntax::Kind::Cast ? Resolution::Temporary : Resolution::TypeName;
    return k == syntax::Kind::Call || k == syntax::Kind::Binary || k == syntax::Kind::Unary || k == syntax::Kind::Postfix ||
                   k == syntax::Kind::Assign || k == syntax::Kind::Subscript || dtor     // an Assign's: boundOperator's `r += b`; m8r5e64's `a[i]`
         ? Resolution::Call : Resolution::Callee;
}

// `iterator at = m.find(k)` over a dependent `k`: the call's result is the local (Templates::ownedLocal), the read's constructor no record.
bool Typer::elidedLocal(const Parser &p, const std::string &binding, syntax::NodeId id) {
    return !binding.empty() && p.syntaxTree_.node(id).kind == syntax::Kind::Var && p.tmpl_.bound_.at(binding).plains.count(id.v) != 0;
}

bool Typer::pointerCall(const Parser &p, const std::string &binding, syntax::NodeId id) {
    return !binding.empty() && p.syntaxTree_.node(id).kind == syntax::Kind::Call &&
           p.tmpl_.pointerCallee(id, p.tmpl_.bound_.at(binding).s) != nullptr;
}

// `o.fp(x)` returning a class: the record completeCall gives a call through a pointer, its function type bound.
Resolution Typer::pointerCallRecord(const Parser &p, const std::string &binding, syntax::NodeId id) {
    if (!pointerCall(p, binding, id) || !p.tmpl_.pointerCallee(id, p.tmpl_.bound_.at(binding).s)->returns()->isStructOrUnion()) return Resolution();
    Parser::Resolved r = Parser::resolvedAs(Parser::Resolved::Call, p.tmpl_.pointerCallee(id, p.tmpl_.bound_.at(binding).s), std::string());
    r.indirect = true;
    return copied(r);
}

// [expr.mptr.oper] in a made body (Templates::memberPointersApplied): the parser's noteValue of `o.*p`, or completeCall's record of
// a member function called through one.
Resolution Typer::appliedRecord(const Parser &p, const std::string &binding, syntax::NodeId id) {
    if (binding.empty() || p.tmpl_.bound_.at(binding).applied.count(id.v) == 0) return Resolution();
    const bool call = p.syntaxTree_.node(id).kind == syntax::Kind::Call;
    Parser::Resolved r = Parser::resolvedAs(call ? Parser::Resolved::Call : Parser::Resolved::Value, p.tmpl_.bound_.at(binding).applied.at(id.v).type);
    r.hasThis = r.indirect = call;
    return copied(r);
}

// `&C<T>::f` under a binding: the function's address, recorded as the parser's functionAddress records it.
Resolution Typer::addressOf(const Parser &p, std::size_t f) {
    const Signature &sig = p.lookup_.functions_[f];
    Parser::Resolved r = Parser::resolvedAs(Parser::Resolved::Function, p.types_.functionType(sig.returns, sig.params, sig.variadic), sig.symbol, -1, 0,
                                            sig.owner.empty() ? nullptr : p.lookup_.findTypedef(sig.owner));
    r.name = sig.owner + "::" + sig.name;
    return copied(r);
}

Resolution Typer::boundCall(syntax::NodeId id) const {
    Resolution out;
    if (binding_.empty()) return out;
    const std::map<std::uint32_t, std::size_t> &calls = p_.tmpl_.bound_.at(binding_).calls;
    const std::map<std::uint32_t, std::size_t>::const_iterator c = calls.find(id.v);
    const std::map<std::uint32_t, std::size_t>::const_iterator a = p_.tmpl_.bound_.at(binding_).addresses.find(id.v);
    if (a != p_.tmpl_.bound_.at(binding_).addresses.end()) return addressOf(p_, a->second);
    const auto e = p_.tmpl_.bound_.at(binding_).enumerators.find(id.v);     // `T::e` (Templates::substShape)
    if (e != p_.tmpl_.bound_.at(binding_).enumerators.end()) {
        out.what = Resolution::Enumerator, out.type = TypeTable::id(e->second.second), out.value = e->second.first;
        return out;
    }
    const auto through = p_.tmpl_.bound_.at(binding_).through.find(id.v);     // cx-m87av: `B<T>::m`, as qualifiedMemberThroughThis records it
    if (through != p_.tmpl_.bound_.at(binding_).through.end()) {
        const std::string &text = p_.syntaxTree_.text(id);
        return copied(Parser::resolvedAs(Parser::Resolved::Member, through->second.type, text.substr(text.rfind(':') + 1), through->second.offset, 0,
                                         through->second.owner));
    }
    const auto sm = p_.tmpl_.bound_.at(binding_).statics.find(id.v);     // cx-m87ar: `T::s`, which the read left with no record
    const auto in = p_.scopedStatics_.find(id.v);
    if (sm != p_.tmpl_.bound_.at(binding_).statics.end() && in != p_.scopedStatics_.end() && p_.resolutions_.count(id.v) == 0) {
        const auto owner = p_.tmpl_.substitute(p_.tmpl_.bound_.at(binding_).s, in->second.first);     // the replay's: the class named
        return copied(Parser::resolvedAs(Parser::Resolved::StaticMember, sm->second.type, sm->second.symbol, -1, 0, owner.type != nullptr ? owner.type->unqualified() : nullptr));
    }
    const auto &plains = p_.tmpl_.bound_.at(binding_).plains;
    const auto plain = plains.find(id.v);
    if (plain != plains.end() && p_.syntaxTree_.node(id).kind != syntax::Kind::Var) {     // R5: `__sort_less<T>()`, the parser's plain temporary - its callee the class's name
        const syntax::Kind k = p_.syntaxTree_.node(id).kind;     // a Cast's: `C(c)` copied by its bytes (Templates::classCastTemporary)
        out.what = k == syntax::Kind::Call || k == syntax::Kind::Cast ? Resolution::Temporary : Resolution::TypeName;
        out.type = TypeTable::id(plain->second);
        return out;
    }
    if (c == calls.end()) return out;
    const Signature &f = p_.lookup_.functions_[c->second];
    if (p_.syntaxTree_.node(id).kind == syntax::Kind::Var) {     // R5-e: a class local's constructor (ownedLocal), the parser's own record
        out.what = Resolution::Call, out.symbol = f.symbol, out.serial = p_.declaredLocals_.at(id.v).serial;
        return out;
    }
    out.what = boundWhat(p_, id, c->second);
    out.type = TypeTable::id(p_.tmpl_.chosenType(binding_, id.v));
    if (p_.tmpl_.boundTemporary(c->second) != nullptr) out.type = TypeTable::id(p_.tmpl_.boundTemporary(c->second));     // R5-e's class
    out.hasThis = p_.tmpl_.bound_.at(binding_).members.count(id.v) != 0;     // a member call's (Templates::boundMemberCall)
    out.symbol = f.symbol;
    // [class.virtual]/9: a virtual function's call, the parser's record of it - the slot it reads in the table of the class `this` is.
    // `Base<T>::f()` names the function itself ([expr.call]/1): no slot.
    if (out.hasThis && f.isVirtual && out.what == Resolution::Call && p_.scopedCallees_.count(p_.syntaxTree_.child(id, 0).v) == 0) {
        out.vslot = p_.classes_.slotOf(p_.types_.type(out.type)->params()[0]->pointee()->unqualified(), f);
        out.indirect = true;
    }
    return out;
}

void Typer::record(syntax::NodeId id, TypedId t) {
    if (p_.syntaxTree_.node(id).kind == syntax::Kind::Var && p_.declaredLocals_.count(id.v) != 0) {
        // A local's `var` carries the record its names carry - kind Local, the parser's serial, a static one's name - so
        // the lowering can tell a static, and lay an alignas local's slot by its serial (FunctionFacts::localAligns).
        Resolution out;
        out.what = Resolution::Local;
        out.symbol = p_.tmpl_.localUnder(binding_, p_.declaredLocals_.at(id.v).staticName);
        out.serial = p_.declaredLocals_.at(id.v).serial;
        out.type = bound(TypeTable::id(p_.declaredLocals_.at(id.v).type));
        if (p_.dependentType(p_.types_.type(out.type)) && autoType(p_, binding_, id) != nullptr) out.type = TypeTable::id(autoType(p_, binding_, id));
        out.isVolatile = p_.declaredLocals_.at(id.v).isVolatile;
        tree_.setResolution(t, out);
    }
    if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).assigns.count(id.v) != 0) boundAssigns_[t.v] = std::make_pair(p_.tmpl_.bound_.at(binding_).assigns.at(id.v).first, TypeTable::id(p_.tmpl_.bound_.at(binding_).assigns.at(id.v).second));
    NewFacts f;     // R5-i: a made body's `new` or `delete` of a scalar (Templates::boundNew) - the read's facts, its type bound
    if (!binding_.empty() && newFacts(id, TypedId(), f)) f.made = bound(f.made), f.cookie = 0, boundNew_[t.v] = f;
    const bool heldDelete = !binding_.empty() && p_.tmpl_.bound_.at(binding_).deletes.count(id.v) != 0 &&
                            !p_.tmpl_.bound_.at(binding_).deletes.at(id.v).symbol.empty();     // Templates::heldDelete's, the read's facts none
    if (heldDelete) f = NewFacts(), f.symbol = p_.tmpl_.bound_.at(binding_).deletes.at(id.v).symbol;
    if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).deletes.count(id.v) != 0 && (heldDelete || newFacts(id, TypedId(), f))) {     // boundDelete's
        const Templates::Deleted &d = p_.tmpl_.bound_.at(binding_).deletes.at(id.v);
        const TypeId read = f.made.valid() ? bound(f.made) : TypeId();     // `new const T()`: the read's cv stays on the class made
        f.made = read.valid() && p_.types_.type(read)->unqualified() == d.made ? read : d.made->id();
        f.dtor = d.vectorLoop.empty() ? d.dtor : std::string(), f.dtorSig = TypeTable::id(d.dtorSig), f.dslot = d.dslot;
        f.vectorLoop = d.vectorLoop, f.cookie = d.cookie;     // `delete[] p`'s loop (Lowering::deleteArray)
        if (d.placed) f.placed = true, f.symbol = "$placed", f.userArgs = 0, f.allocSig = TypeId();     // newExpression's reserved form
        if (!d.ctor.empty()) f.ctor = d.ctor, f.ctorSig = TypeTable::id(d.ctorSig);
        f.bytesCopied = f.bytesCopied || d.bytes;
        f.ctorZero = f.ctorZero || d.zero;
        f.ctorDefaulted = f.ctorDefaulted || d.defaulted != static_cast<std::size_t>(-1);
        boundNew_[t.v] = f;
    }
    const Resolution chosen = boundCall(id);
    std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (pointerCall(p_, binding_, id)) r = p_.resolutions_.end();     // `o.fp(x)`: through the pointer, by the rule (Templates::pointerCallee)
    if (elidedLocal(p_, binding_, id)) r = p_.resolutions_.end();
    if (chosen.what != Resolution::None) {
        tree_.setResolution(t, chosen);
    } else if (appliedRecord(p_, binding_, id).what != Resolution::None) {
        tree_.setResolution(t, appliedRecord(p_, binding_, id));
    } else if (pointerCallRecord(p_, binding_, id).what != Resolution::None) {
        tree_.setResolution(t, pointerCallRecord(p_, binding_, id));
    } else if (r == p_.resolutions_.end() && boundMembers_.count(id.v) != 0) {
        tree_.setResolution(t, boundMembers_.at(id.v));
    } else if (r != p_.resolutions_.end()) {
        Resolution out = copied(r->second);
        if (!binding_.empty() && out.type.valid()) out.type = r->second.what == Parser::Resolved::Value ? boundValue(out.type) : bound(out.type);
        out.type = madeValueType(p_, binding_, id.v, out.type);     // `T v`: its declared type, not the read's int
        if (out.type.valid() && r->second.what == Parser::Resolved::Local && p_.dependentType(p_.types_.type(out.type)) && autoType(p_, binding_, id) != nullptr)
            out.type = TypeTable::id(autoType(p_, binding_, id));     // m8r5k47
        out.type = classNewType(p_, binding_, id.v, out.type);
        if (!binding_.empty() && out.owner.valid()) out.owner = bound(out.owner);     // a covered class's member: the class the program uses
        if (!binding_.empty()) out.symbol = out.what == Resolution::Local ? p_.tmpl_.localUnder(binding_, out.symbol) : p_.tmpl_.symbolUnder(out.symbol, binding_);
        if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).statics.count(id.v) != 0) {     // m8r5e14: the made class's own static
            const Type::StaticMember &sm = p_.tmpl_.bound_.at(binding_).statics.at(id.v);
            out.symbol = sm.symbol, out.serial = sm.folded ? 1 : -1, out.value = sm.value;
        }
        if (!binding_.empty() && r->second.what == Parser::Resolved::Member)      // the offset the program's class lays it at
            out.serial = p_.tmpl_.offsetUnder(p_.tmpl_.bound_.at(binding_).s, p_.tmpl_.memberOwner(p_.tmpl_.bound_.at(binding_), r->second.owner, p_.syntaxTree_.text(id)),
                                               p_.syntaxTree_.text(id), out.serial);
        if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).values.count(id.v) != 0)
            out.value = Templates::foldedOf(p_.tmpl_.bound_.at(binding_).values.at(id.v));     // slice 2f: the replay's value
        tree_.setResolution(t, out);
    }
    if (p_.castTypes_.count(id.v) != 0 || p_.refCastTypes_.count(id.v) != 0) {
        const std::pair<TypeId, bool> c = p_.tmpl_.castRecord(id.v, binding_);
        // [expr.cast]/1, [expr.static.cast]/1: to `T &` an lvalue, to `T &&` an xvalue (a function's an lvalue), else a prvalue
        const bool refCast = p_.refCastTypes_.count(id.v) != 0;     // a named cast to a reference: its record holds the referent
        ValueCategory is = c.second ? ValueCategory::Xvalue : refCast ? ValueCategory::Lvalue : ValueCategory::Unknown;
        if (!c.second && !refCast && c.first.valid()) {
            const Type &ct = *p_.types_.type(c.first);
            is = !ct.isReference() ? ValueCategory::Prvalue
               : ct.isRValueReference() && !ct.referent()->isFunction() ? ValueCategory::Xvalue : ValueCategory::Lvalue;
        }
        tree_.setCast(t, c.first, is);
        // `(T)v` and `T(v)`: noteCast hands the replay's no-op conversion its operand's record; a named cast's noteKeywordForm none.
        const TypedId o = tree_.node(t).count == 1 ? tree_.child(t, 0) : TypedId();
        const bool keyword = p_.syntaxTree_.text(id).find("_cast<") != std::string::npos;
        if (!binding_.empty() && o.valid() && !keyword && tree_.node(o).resolved != 0 && p_.refCastTypes_.count(id.v) == 0 &&
            p_.tmpl_.recordsOperand(id, tree_.node(o).type, p_.types_.type(c.first)))
            tree_.setResolution(t, tree_.resolution(o));
    }
    const auto form = p_.varForms_.find(id.v);
    if (form != p_.varForms_.end()) tree_.setInitForm(t, form->second);
    const auto bounds = p_.varBounds_.find(id.v);
    if (bounds != p_.varBounds_.end()) tree_.setBounds(t, bounds->second);
    const auto parts = p_.forParts_.find(id.v);
    if (parts != p_.forParts_.end()) tree_.setForParts(t, parts->second);
    const auto k = p_.keywordValues_.find(id.v);
    if (k != p_.keywordValues_.end()) tree_.setFolded(t, k->second.first, TypeTable::id(k->second.second));
    // R5-b: a read's `T()` of a scalar or a pointer under the binding is its zero, as functionalCast notes a plain one's
    const TypeId zero = binding_.empty() || k != p_.keywordValues_.end() || p_.castTypes_.count(id.v) == 0 ? TypeId()
                      : TypeTable::id(p_.tmpl_.valueInitScalar(id, p_.types_.type(p_.tmpl_.castRecord(id.v, binding_).first)));
    if (zero.valid()) tree_.setFolded(t, 0, zero);
    // R5-l: a read's dependent `sizeof` at its type's size under the binding (Templates::sizedUnder, substShape's test)
    if (!binding_.empty() && p_.tmpl_.sizedUnder(p_.tmpl_.bound_.at(binding_).s, id) != nullptr)
        tree_.setFolded(t, p_.tmpl_.sizedWorth(p_.tmpl_.bound_.at(binding_).s, id), TypeTable::id(p_.types_.get(p_.target_.sizeType())));
    if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).s.packSizes.count(id.v) != 0)     // `sizeof...(Ns)` of a value pack
        tree_.setFolded(t, static_cast<long long>(p_.tmpl_.bound_.at(binding_).s.packSizes.at(id.v)), TypeTable::id(p_.types_.get(p_.target_.sizeType())));
    if (!binding_.empty() && p_.tmpl_.bound_.at(binding_).folds && p_.tmpl_.bound_.at(binding_).values.count(id.v) != 0)     // R3 3R-d's
        tree_.setFolded(t, Templates::foldedOf(p_.tmpl_.bound_.at(binding_).values.at(id.v)), TypeTable::id(tree_.node(t).type));
    // A case label's value as the parser folded it ([stmt.switch]/2), on the `case` node.
    const auto cs = p_.caseFacts_.find(id.v);
    if (cs != p_.caseFacts_.end() && !cs->second.isDefault) {
        const bool own = !binding_.empty() && p_.tmpl_.bound_.at(binding_).values.count(id.v) != 0;     // Templates::casesUnder's
        tree_.setFolded(t, own ? Templates::foldedOf(p_.tmpl_.bound_.at(binding_).values.at(id.v)) : cs->second.value, TypeId());
    }
    std::unordered_map<std::uint32_t, Parser::LiteralRead>::const_iterator lit = p_.literalTokens_.find(id.v);
    if (lit != p_.literalTokens_.end()) {
        const Token &token = lit->second.token;
        const auto str = p_.stringLiterals_.find(id.v);
        const bool made = str != p_.stringLiterals_.end() && p_.patternLiterals_.count(str->second.first) != 0;     // a pattern's, in a made body
        tree_.setLiteral(t, token, str == p_.stringLiterals_.end() ? std::string() : made ? p_.madeString(str->second.first, binding_.empty() ? lowered_ : binding_) : str->second.first);
        // An integer or character literal's value is a fact of the token; a floating one is its token's dvalue.
        if (token.kind == TokenKind::Num && !token.isFloat && tree_.node(t).type != nullptr)
            tree_.setFolded(t, token.value, TypeTable::id(tree_.node(t).type));
    }
    // `true`, `false` and `nullptr` have no token recorded; their values are the words'.
    if (p_.syntaxTree_.node(id).kind == syntax::Kind::WordLit && tree_.node(t).type != nullptr)
        tree_.setFolded(t, p_.syntaxTree_.text(id) == "true" ? 1 : 0, TypeTable::id(tree_.node(t).type));
}

// [lex.icon] table 6 and [lex.fcon]: a literal's type from its token, the decimal ladder and the hex or octal one.
const Type *Typer::literal(syntax::NodeId id) {
    std::unordered_map<std::uint32_t, Parser::LiteralRead>::const_iterator at = p_.literalTokens_.find(id.v);
    if (at == p_.literalTokens_.end()) return nullptr;
    const Token &t = at->second.token;
    TypeTable &types = p_.types_;
    if (t.kind == TokenKind::Str) {
        if (!at->second.alone || t.wide || t.prefix != 0) return nullptr;     // adjacent pieces and wide units: not yet
        return types.arrayOf(types.withConst(types.get(Kind::Char)), static_cast<long long>(t.text.size()) + 1);
    }
    if (t.isFloat) return types.get(t.suffixF ? Kind::Float : t.suffixL ? Kind::LongDouble : Kind::Double);
    if (t.prefix == 'u') return types.get(Kind::Char16);
    if (t.prefix == 'U') return types.get(Kind::Char32);
    if (t.wide) return types.get(Kind::WChar);
    if (t.isChar && !t.suffixU && !t.suffixL && !t.suffixLL) return types.get(Kind::Char);
    const unsigned long long u = static_cast<unsigned long long>(t.value);
    const Target &target = p_.target_;
    struct Fits {
        TypeTable &types; const Target &target; unsigned long long u;
        bool operator()(Kind k) const {
            const Type *c = types.get(k);
            const int bits = c->size(target) * 8;
            const unsigned long long limit = c->isSigned(target) ? (1ULL << (bits - 1)) - 1
                                           : bits >= 64 ? ~0ULL : (1ULL << bits) - 1;
            return u <= limit;
        }
    } fits = { types, target, u };
    std::vector<Kind> ladder;
    if (t.suffixU && t.suffixLL) ladder.push_back(Kind::ULongLong);
    else if (t.suffixLL) { ladder.push_back(Kind::LongLong); ladder.push_back(Kind::ULongLong); }
    else if (t.suffixU && t.suffixL) { ladder.push_back(Kind::ULong); ladder.push_back(Kind::ULongLong); }
    else if (t.suffixU) { ladder.push_back(Kind::UInt); ladder.push_back(Kind::ULong); ladder.push_back(Kind::ULongLong); }
    else if (t.suffixL) {
        ladder.push_back(Kind::Long);
        if (!t.decimal) ladder.push_back(Kind::ULong);
        ladder.push_back(Kind::LongLong);
        ladder.push_back(Kind::ULongLong);
    } else {
        ladder.push_back(Kind::Int);
        if (!t.decimal) ladder.push_back(Kind::UInt);
        ladder.push_back(Kind::Long);
        if (!t.decimal) ladder.push_back(Kind::ULong);
        ladder.push_back(Kind::LongLong);
        ladder.push_back(Kind::ULongLong);
    }
    for (std::size_t i = 0; i + 1 < ladder.size(); i++)
        if (fits(ladder[i])) return types.get(ladder[i]);
    return types.get(ladder.back());
}

// **What the parser resolved this node to, recorded where it resolved it** (M2.16): a name's entity, a member's, the
// function a call or an overloaded operator reached, a class temporary's class. Nothing is looked up after the file.
const Type *Typer::resolvedType(syntax::NodeId id, syntax::Kind kind) const {
    const Resolution chosen = boundCall(id);
    const Parser::Resolved made = Parser::resolvedAs(chosen.what, p_.types_.type(chosen.type), chosen.symbol);
    std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (chosen.what == Resolution::None && (pointerCall(p_, binding_, id) || appliedRecord(p_, binding_, id).what != Resolution::None)) return nullptr;
    if (chosen.what == Resolution::None && (r == p_.resolutions_.end() || r->second.type == nullptr)) return nullptr;
    const Parser::Resolved &res = chosen.what != Resolution::None ? made : r->second;
    const Type *t = res.type;
    switch (res.what) {
        case Parser::Resolved::Call:
            // A call's, an overloaded operator's, a constructor's: the value is what the function returns.
            t = t->isFunction() ? t->returns() : nullptr;
            break;
        case Parser::Resolved::Function:
            // A function named as a value, `f` or `&f`: the pointer [conv.func] makes of it, as the parser lowers it.
            if (kind != syntax::Kind::Name && kind != syntax::Kind::Unary) return nullptr;
            t = p_.types_.pointerTo(t);
            break;
        case Parser::Resolved::Callee: case Parser::Resolved::TypeName:
            // A callee is the function itself, or the class a temporary's callee names; neither is an operand.
            return t;
        case Parser::Resolved::Value:
            return nullptr;     // the parser's own answer for a form: read only where the rule below has none
        case Parser::Resolved::Local: case Parser::Resolved::Global:
        case Parser::Resolved::Enumerator: case Parser::Resolved::This:
            if (kind != syntax::Kind::Name && kind != syntax::Kind::This) return nullptr;
            break;
        case Parser::Resolved::StaticMember:
            // `C::s`, `o.s` and `p->s` name the one object alike ([class.static]/1).
            if (kind != syntax::Kind::Name && kind != syntax::Kind::Member) return nullptr;
            break;
        case Parser::Resolved::Member:
            if (kind != syntax::Kind::Name && kind != syntax::Kind::Member) return nullptr;
            break;
        case Parser::Resolved::Temporary:
            if (kind != syntax::Kind::Call && kind != syntax::Kind::Name && kind != syntax::Kind::Cast) return nullptr;
            break;
        case Parser::Resolved::None:
            return nullptr;
    }
    // A reference reads as what it refers to, as every mention of one is lowered.
    if (t != nullptr && t->isReference()) t = t->referent();
    return t;
}

// M8.2: `o.m` or `p->m` of a class bound to a type parameter, made as the replay's member access makes it (Templates::substShape).
TypeId Typer::boundMember(syntax::NodeId id, TypeId object) {
    const std::string &op = p_.syntaxTree_.text(id);
    const bool arrow = op.compare(0, 2, "->") == 0;
    if (binding_.empty() || !object.valid() || p_.resolutions_.count(id.v) != 0) return TypeId();
    TypeId pointer = object;
    if (arrow && p_.types_.type(pointer)->unqualified()->isStructOrUnion()) {     // Templates::arrowObjectClass's operator->, its answer
        const std::map<std::string, Templates::Bound>::const_iterator b = p_.tmpl_.bound_.find(binding_);
        const syntax::NodeId o = p_.syntaxTree_.child(id, 0);
        pointer = b != p_.tmpl_.bound_.end() && b->second.arrows.count(o.v) != 0 ? TypeTable::id(b->second.arrows.at(o.v).second->returns()) : TypeId();
    }
    if (arrow && (!pointer.valid() || !p_.types_.type(pointer)->isPointer())) return TypeId();
    const TypeId obj = arrow ? TypeTable::id(p_.types_.type(pointer)->pointee()) : object;
    const Type &o = *p_.types_.type(obj)->unqualified();
    if (!o.isStructOrUnion() || o.findMember(op.substr(arrow ? 2 : 1)) == nullptr) return TypeId();
    const Resolution r = copied(p_.memberRecord(p_.types_.type(obj), *o.findMember(op.substr(arrow ? 2 : 1)), op.substr(arrow ? 2 : 1), 0));
    boundMembers_[id.v] = r;
    return r.type;
}

// The type the parser gave a form that names no entity - new, delete, throw, a lambda, a cast to a reference, a
// conditional of class arms, a string with a prefix - where the typer's own rule has no answer.
const Type *Typer::recordedValue(syntax::NodeId id) {
    std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Value) return nullptr;
    recorded_++;
    source_[id.v] = 'v';
    return r->second.type;
}

// A name: a local of this function's scopes, which the typer saw declared, else the entity the parser recorded for it.
const Type *Typer::named(syntax::NodeId id, syntax::NodeId *decl) {
    const std::string &name = p_.syntaxTree_.text(id);
    const Type *t = nullptr;
    const auto e = p_.resolutions_.find(id.v);     // a block's enumerator, which hides an outer block's variable ([basic.scope.hiding]/1)
    const bool constant = e != p_.resolutions_.end() && e->second.what == Parser::Resolved::Enumerator;
    for (std::size_t i = constant ? 0 : scopes_.size(); t == nullptr && i > 0; i--) {
        std::unordered_map<std::string, Declared>::const_iterator it = scopes_[i - 1].find(name);
        if (it != scopes_[i - 1].end()) { t = it->second.type; *decl = it->second.decl; }
    }
    if (t != nullptr && t->isReference()) t = t->referent();
    if (t == nullptr && (t = p_.types_.type(bound(TypeTable::id(resolvedType(id, syntax::Kind::Name))))) != nullptr) source_[id.v] = 'e';
    const auto r = binding_.empty() ? p_.resolutions_.end() : p_.resolutions_.find(id.v);
    if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Member)     // `bytes[sizeof(T)]`: the made class's bound
        t = p_.tmpl_.boundUnder(p_.tmpl_.bound_.at(binding_).s, p_.tmpl_.memberOwner(p_.tmpl_.bound_.at(binding_), r->second.owner, name), name, t);
    if (t != nullptr && source_[id.v] == 'e' && p_.dependentType(t) && autoType(p_, binding_, id) != nullptr) t = autoType(p_, binding_, id);     // `pad->second * k`
    if (t != nullptr && t->isReference()) t = t->referent();
    if (t != nullptr && source_[id.v] == 'e') t = p_.types_.type(madeValueType(p_, binding_, id.v, TypeTable::id(t)));     // valueShape's `types`
    return t;
}

static bool isClass(const Type *t) { return t->unqualified()->isStructOrUnion(); }

static bool scalarOrArray(const Type *t) { return t != nullptr && (t->isArithmetic() || t->isPointer() || t->isArray()); }

const Type *Typer::expression(syntax::NodeId id, const std::vector<const Type *> &parts) {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Kind kind = st.node(id).kind;
    const std::string &op = st.text(id);
    TypeTable &types = p_.types_;
    const Type *a = parts.size() > 0 ? parts[0] : nullptr;
    const Type *b = parts.size() > 1 ? parts[1] : nullptr;
    // [class.conv.fct]: an operator's class operand as the conversion function the parser called on it made it.
    for (std::size_t i = 0; (kind == syntax::Kind::Unary || kind == syntax::Kind::Binary) && i < parts.size() && i < 2; i++) {
        const std::string &under = binding_.empty() ? lowered_ : binding_;     // m8r5k37: a made body's `!a`, its conversion
        const std::map<std::string, Templates::Bound>::const_iterator made = under.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(under);
        if (parts[i] != nullptr && isClass(parts[i]) && made != p_.tmpl_.bound_.end() && made->second.converts.count(st.child(id, i).v) != 0) {
            const Type &r = *made->second.converts.at(st.child(id, i).v).second->returns();     // Templates::notConverted's
            (i == 0 ? a : b) = r.isReference() ? r.referent() : &r;
            continue;
        }
        const std::unordered_map<std::uint32_t, std::uint32_t>::const_iterator c = p_.conversionCalls_.find(st.child(id, i).v);
        if (parts[i] == nullptr || !isClass(parts[i]) || c == p_.conversionCalls_.end() || p_.resolvedTable_[c->second].type == nullptr ||
            !p_.resolvedTable_[c->second].type->isFunction())
            continue;
        const Type &r = *p_.resolvedTable_[c->second].type->returns();
        (i == 0 ? a : b) = r.isReference() ? r.referent() : &r;
    }
    // A call, an overloaded operator, a member access, `this` or a class temporary: what the parser recorded.
    if (const Type *r = p_.types_.type(bound(TypeTable::id(resolvedType(id, kind))))) { source_[id.v] = 'e'; return r; }
    // An array operand of arithmetic is its first element's address.
    const Type *da = a != nullptr && a->isArray() ? types.pointerTo(a->pointee()) : a;
    const Type *db = b != nullptr && b->isArray() ? types.pointerTo(b->pointee()) : b;
    switch (kind) {
        case syntax::Kind::IntLit: case syntax::Kind::FloatLit: case syntax::Kind::CharLit: case syntax::Kind::StringLit:
            return literal(id);
        case syntax::Kind::WordLit:
            return types.get(op == "nullptr" ? Kind::NullPtr : Kind::Bool);
        case syntax::Kind::Unary:
            // A class's operator is overload resolution's, and carries a Call record, answered above.
            if (a == nullptr) return nullptr;
            if (op == "&" && !a->isFunction()) return types.pointerTo(a);
            if (op == "*" && da->isPointer() && !da->pointee()->isFunction()) return da->pointee();
            // [conv.func]: `*f` of a pointer to a function designates it, and is that pointer again wherever it is read.
            if (op == "*" && da->isPointer()) return da;
            if (op == "!" && (a->pointsToMember() || !isClass(a))) return p_.rules().truthType();     // [conv.bool], a pointer to a member function's too
            if (isClass(a)) return nullptr;
            if ((op == "+" || op == "-") && a->isArithmetic()) return p_.promote(a);
            if (op == "+" && da->isPointer()) return da;      // [expr.unary.op]/7
            if (op == "~" && a->isInteger()) return p_.promote(a);
            if (op == "*" && da->isPointer() && !da->pointee()->isFunction()) return da->pointee();
            if (op == "&" && !a->isFunction()) return types.pointerTo(a);
            if ((op == "++" || op == "--") && (a->isArithmetic() || a->isPointer())) return a;
            return nullptr;
        case syntax::Kind::Postfix:
            return a != nullptr && (a->isArithmetic() || a->isPointer()) ? a->unqualified() : nullptr;
        case syntax::Kind::Binary:
            if (op == ".*" || op == "->*") return types.type(appliedRecord(p_, binding_, id).type);     // else the parser's own (recordedValue)
            if (a == nullptr || b == nullptr) return nullptr;
            // [expr.eq]/2: a pointer to a member function against nullptr, or 0, is a truth value.
            if ((op == "==" || op == "!=") &&
                ((a->unqualified()->isMemberFunctionPointer() && (b->isNullPtr() || Templates::zeroLiteral(st, st.child(id, 1)))) ||
                 (b->unqualified()->isMemberFunctionPointer() && (a->isNullPtr() || Templates::zeroLiteral(st, st.child(id, 0))))))
                return p_.rules().truthType();
            // [expr.log.and]/1 with [conv.bool]: a pointer to a member of either kind is a truth value too.
            if ((op == "&&" || op == "||") && (scalarOrArray(a) || a->pointsToMember()) && (scalarOrArray(b) || b->pointsToMember()))
                return p_.rules().truthType();
            if (isClass(a) || isClass(b)) return nullptr;
            // [expr.eq]/2: a pointer to a data member compares for equality alone, with one or with a null.
            if ((op == "==" || op == "!=") && (a->isMemberPointer() || b->isMemberPointer())) return p_.rules().truthType();
            if (op == "==" || op == "!=" || op == "<" || op == "<=" || op == ">" || op == ">=" ||
                op == "&&" || op == "||")
                return (scalarOrArray(a) || a->isNullPtr()) && (scalarOrArray(b) || b->isNullPtr()) ? p_.rules().truthType() : nullptr;
            if (op == "<<" || op == ">>") return a->isInteger() && b->isInteger() ? p_.promote(a) : nullptr;
            if (a->isArithmetic() && b->isArithmetic()) return p_.usualArithmetic(a, b);
            if ((op == "+" || op == "-") && da->isPointer() && b->isInteger()) return da;
            if (op == "+" && a->isInteger() && db->isPointer()) return db;
            if (op == "-" && da->isPointer() && db->isPointer()) return p_.ptrdiffType();
            return nullptr;
        case syntax::Kind::Assign:
            // A class assigned with no operator= of its own is copied by its bytes, and the result is the object.
            return a != nullptr && (a->isArithmetic() || a->isPointer() || ((isClass(a) || a->isMemberPointer()) && op == "=")) ? a : nullptr;
        case syntax::Kind::Comma:
            return b;
        case syntax::Kind::Conditional: {
            const Type *x = parts.size() > 1 ? parts[1] : nullptr, *y = parts.size() > 2 ? parts[2] : nullptr;
            if (x == nullptr || y == nullptr) return nullptr;
            // [expr.cond]/4: scalar arms one type but for const meet at the const one, as an lvalue conditional of them does.
            if (x != y && x->unqualified() == y->unqualified() && (x->isArithmetic() || x->isPointer())) return x->isConst() ? x : y;
            if (x->unqualified() == y->unqualified()) return x->unqualified();     // [expr.cond]/6: one type
            if (x->isArray() || x->isFunction() || y->isArray() || y->isFunction()) x = p_.decayedType(x), y = p_.decayedType(y);
            if (x->unqualified() == y->unqualified()) return x->unqualified();
            if (x->isArithmetic() && y->isArithmetic()) return p_.usualArithmetic(x, y);
            if (Templates::pointerBesideNull(st, id, x, y) != nullptr) return Templates::pointerBesideNull(st, id, x, y);
            // [expr.cond]/3: an arm the parser converted to the other arm's class meets it there.
            for (std::uint32_t arm = 1; arm <= 2; arm++)
                if (isClass(parts[3 - arm]) && convertedTo(st.child(id, arm), *parts[3 - arm]->unqualified())) return parts[3 - arm]->unqualified();
            return x->isPointer() && y->isPointer() ? p_.compositePointer(x, y) : nullptr;     // [expr.cond]/6 with [expr]/13
        }
        case syntax::Kind::Subscript:
            if (da != nullptr && da->isPointer() && b != nullptr && b->isInteger()) return da->pointee();
            if (db != nullptr && db->isPointer() && a != nullptr && a->isInteger()) return db->pointee();
            return nullptr;
        case syntax::Kind::Call:
            // Through a pointer to a function, or a function the call named: what it returns; an object's call has a record.
            if (da != nullptr && da->isPointer() && da->pointee()->isFunction()) return da->pointee()->returns();
            if (a != nullptr && a->isFunction()) return a->returns();
            return nullptr;
        case syntax::Kind::Throw: case syntax::Kind::Delete:
            return types.get(Kind::Void);        // [expr.throw]/1, [expr.delete]/1
        case syntax::Kind::Member:
            // An explicit destructor call or a pseudo-destructor, `p->~T()`, is void; any other member has a record.
            return op.find("~") != std::string::npos ? types.get(Kind::Void) : types.type(boundMember(id, TypeTable::id(a)));

        case syntax::Kind::Cast: {
            std::unordered_map<std::uint32_t, const Type *>::const_iterator to = p_.castTypes_.find(id.v);
            if (to == p_.castTypes_.end()) return nullptr;
            const TypeId c = p_.tmpl_.castRecord(id.v, binding_).first;
            return p_.types_.type(c)->isReference() ? p_.types_.type(c)->referent() : p_.types_.type(c);
        }
        case syntax::Kind::Sizeof:
            if (op.compare(0, 6, "sizeof") == 0 || op.compare(0, 7, "alignof") == 0)
                return types.get(p_.target_.sizeType());
            if (op.compare(0, 8, "noexcept") == 0) return types.get(Kind::Bool);
            return nullptr;
        case syntax::Kind::Other: {
            // A braced element the parser built a class temporary of: the class its constructor builds.
            std::string symbol;
            TypeId sig;
            bool zeroFirst = false;
            if (op == "{}" && braced_.count(id.v) != 0 && !temporaryBuilt(id, symbol, sig, zeroFirst)) return types.type(braced_.at(id.v));
            if (op != "{}" || !temporaryBuilt(id, symbol, sig, zeroFirst)) return nullptr;
            const Type &f = *types.type(sig);
            return f.isFunction() && !f.params().empty() && f.params()[0]->isPointer() ? f.params()[0]->pointee()->unqualified() : nullptr;
        }
        default:
            return nullptr;
    }
}

// [dcl.init]/16: a braced argument is the parameter it copy-list-initialises, a reference's the object it binds.
void Typer::expectArguments(syntax::NodeId call) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(call.v);
    if (r == p_.resolutions_.end() || r->second.type == nullptr || !r->second.type->isFunction()) return;
    const Type &fn = *r->second.type;
    for (std::uint32_t i = 1; i < st.node(call).count; i++) {
        const syntax::NodeId c = st.child(call, i);
        const std::size_t at = i - 1 + (r->second.hasThis ? 1 : 0);
        if (st.node(c).kind != syntax::Kind::Other || st.text(c) != "{}" || at >= fn.params().size()) continue;
        const Type &t = *fn.params()[at];
        braced_[c.v] = TypeTable::id((t.isReference() ? t.referent() : &t)->unqualified());
    }
}

// [dcl.init.aggr]/2: the items of `list` initialise an aggregate `t`'s elements or members in order; a `{}` item is
// the subobject it meets, until an item that is no `{}` meets an aggregate - brace elision, which ends the walk.
void Typer::expectBraces(syntax::NodeId list, TypeId t, std::uint32_t first) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (!t.valid() || p_.types_.type(t)->isReference()) return;
    const Type &a = *p_.types_.type(t)->unqualified();
    const bool array = a.isArray() && a.pointee() != nullptr;
    const bool aggregate = a.isStructOrUnion() && !a.polymorphic() && a.bases().empty() &&
                           (!p_.hasConstructors(a.tag()) || (p_.isAggregateClass(&a) && p_.tmpl_.memberTemplates_.count(p_.constructorKey(a.tag())) == 0));
    if (!array && !aggregate) {
        // A class built through its initializer_list constructor: each braced element is the class the list holds.
        ListBuilt built;
        if (a.isStructOrUnion() && listBuilt(list, built))
            for (const ListElement &e : built.elems) {
                const std::uint32_t i = first + e.first;
                if (!e.list || !e.signature.valid() || i >= st.node(list).count) continue;
                const Type &f = *p_.types_.type(e.signature);
                const syntax::NodeId c = st.child(list, i);
                if (f.isFunction() && !f.params().empty() && f.params()[0]->isPointer() && st.node(c).kind == syntax::Kind::Other && st.text(c) == "{}")
                    braced_[c.v] = TypeTable::id(f.params()[0]->pointee()->unqualified());
            }
        return;
    }
    std::size_t m = 0;
    for (std::uint32_t i = first; i < st.node(list).count; i++) {
        TypeId sub = array ? TypeTable::id(a.pointee()) : TypeId();
        if (!array) {
            while (m < a.members().size() && a.members()[m].isBitField() && a.members()[m].name.empty()) m++;
            if (m >= a.members().size() || a.members()[m].anonUnion != nullptr || (a.kind() == Kind::Union && i > first)) return;
            sub = TypeTable::id(a.members()[m++].type);
        }
        const syntax::NodeId c = st.child(list, i);
        const bool braces = st.node(c).kind == syntax::Kind::Other && st.text(c) == "{}";
        if (braces) braced_[c.v] = sub;
        else if (p_.types_.type(sub)->unqualified()->isArray() || p_.types_.type(sub)->unqualified()->isStructOrUnion()) return;
    }
}

TypeId Typer::classNewType(const Parser &p, const std::string &binding, std::uint32_t id, TypeId t) {
    if (binding.empty() || !t.valid() || p.newFacts_.count(id) == 0 || p.tmpl_.bound_.at(binding).deletes.count(id) == 0) return t;
    const auto &was = p.newFacts_.at(id).made;
    const auto &now = p.tmpl_.bound_.at(binding).deletes.at(id).made;
    if (now == nullptr || was == nullptr) return t;
    if (p.types_.type(t) == was) return TypeTable::id(now);
    return p.types_.type(t) == p.types_.pointerTo(was) ? TypeTable::id(p.types_.pointerTo(now)) : t;
}

TypeId Typer::madeValueType(const Parser &p, const std::string &binding, std::uint32_t id, TypeId t) {
    if (binding.empty() || p.tmpl_.bound_.at(binding).valueTypes.count(id) == 0) return t;
    return TypeTable::id(p.tmpl_.bound_.at(binding).valueTypes.at(id));
}

// What a made body's dependent `sizeof` measures, asked of the binding's own pairs (Substituted::from, to) and not of
// Templates::sizedUnder, which made the fold: the type itself, or none where the binding holds no such type.
TypeId Typer::boundMeasured(const Parser &p, const std::string &binding, TypeId t) {
    const Type &w = *p.types_.type(t);
    const Type &m = *(w.isReference() ? w.referent() : &w)->unqualified();     // [expr.sizeof]/2
    if (m.isPointer()) return TypeTable::id(&m);
    if (m.isArray()) return p.dependentType(&m) ? TypeId() : TypeTable::id(&m);
    const TypeId held = boundHeld(p, binding, m);
    if (!held.valid()) return held;
    const Type &h = *p.types_.type(held);
    return TypeTable::id(h.isReference() ? h.referent() : &h);
}

// A member's type under the binding, an array's by its elements; one over nothing is itself.
TypeId Typer::boundLocalMember(const Parser &p, const std::string &binding, const Type &t) {
    if (!p.dependentType(&t)) return TypeTable::id(&t);
    if (!t.isArray()) return boundHeld(p, binding, t);
    const TypeId of = boundLocalMember(p, binding, *t.pointee());
    return of.valid() && t.length() >= 0 ? TypeTable::id(p.types_.arrayOf(p.types_.type(of), t.length())) : TypeId();
}

// `t` rewritten by the binding's pairs, a class template-id over the parameters found by the key its measured arguments spell.
TypeId Typer::boundHeld(const Parser &p, const std::string &binding, const Type &t) {
    const Templates::Substituted &pairs = p.tmpl_.bound_.at(binding).s;
    for (std::size_t i = 0; i < pairs.from.size(); i++)
        if (pairs.from[i] == &t) return TypeTable::id(pairs.to[i]);
    if (p.plainLocals_.count(t.tag()) != 0)     // a local class: the made one, held to its members' own types under the binding
        for (const auto &made : pairs.needed)
            if (made.first == &t) {
                bool same = made.second != nullptr && made.second->members().size() == t.members().size();
                for (std::size_t i = 0; same && i < t.members().size(); i++) same = boundLocalMember(p, binding, *t.members()[i].type) == TypeTable::id(made.second->members()[i].type);
                return same ? TypeTable::id(made.second) : TypeId();
            }
    if (t.unqualified() != &t || t.isPointer()) {
        const TypeId in = boundHeld(p, binding, t.unqualified() != &t ? *t.unqualified() : *t.pointee());
        if (!in.valid()) return in;
        const Type &u = *p.types_.type(in);
        return TypeTable::id(t.isPointer() ? p.types_.pointerTo(&u) : u.isReference() ? &u : p.types_.withConst(&u));
    }
    if (t.kind() == Kind::DependentMember) {     // `typename X::type`
        const TypeId owner = boundHeld(p, binding, *t.pointee());
        if (!owner.valid()) return owner;
        const Type &o = *p.types_.type(owner)->unqualified();
        return p.dependentType(&o) || !o.isStructOrUnion() ? TypeId() : TypeTable::id(p.lookup_.lookupInClass(&o, t.tag()));
    }
    std::string name;
    std::vector<TemplateArg> args;
    if (t.isStructOrUnion() && p.tmpl_.idUnder(pairs, &t, &name, &args)) {
        for (TemplateArg &a : args)
            if (!boundArgument(p, binding, a)) return TypeId();
        const std::string key = p.tmpl_.specializationKey(name, args);
        return p.lookup_.findTypedef(key) != nullptr ? TypeTable::id(p.lookup_.findTypedef(key)) : TypeId();
    }
    return p.dependentType(&t) ? TypeId() : TypeTable::id(&t);
}

// One argument of such an id under the binding: a type by boundHeld, a value by boundWorth, a pack's members each; false where one is not held.
bool Typer::boundArgument(const Parser &p, const std::string &binding, TemplateArg &a) {
    const Templates::Substituted &pairs = p.tmpl_.bound_.at(binding).s;
    if (a.isTemplate) return a.type != nullptr && a.type->isTemplateName();
    if (a.isPack) {
        TemplateArg made = a;
        made.pack.clear(), made.packValues.clear(), made.packExprs.clear(), made.expandsParam = -1;
        for (std::size_t k = 0; k < a.pack.size(); k++) {
            const Type &m = *a.pack[k];
            const std::size_t q = static_cast<std::size_t>(a.expandsParam);
            long long v = k < a.packValues.size() ? a.packValues[k] : 0;
            if (a.expandsParam >= 0 && m.kind() == Kind::TemplateParam && m.length() == a.expandsParam) {
                if (q >= pairs.packs.size()) return false;
                made.pack.insert(made.pack.end(), pairs.packs[q].begin(), pairs.packs[q].end());
                made.packValues.insert(made.packValues.end(), pairs.packs[q].values.begin(), pairs.packs[q].values.end());
                continue;
            }
            if (k < a.packExprs.size() && a.packExprs[k] != nullptr) { if (!boundWorth(p, binding, *a.packExprs[k], v)) return false; }
            else if (a.packIsValue && m.kind() == Kind::TemplateParam) {
                if (pairs.members.count(static_cast<int>(m.length())) == 0) return false;
                v = pairs.members.at(static_cast<int>(m.length()));
            }
            const TypeId held = a.packIsValue ? TypeId() : boundHeld(p, binding, m);
            if (!a.packIsValue && !held.valid()) return false;
            made.pack.push_back(a.packIsValue ? p.types_.get(Kind::Int) : p.types_.type(held));     // a value's type is no part of the key
            made.packValues.push_back(v);
        }
        if (!a.packIsValue) made.packValues.clear();
        a = made;
        return true;
    }
    if (a.isType) {
        const TypeId held = boundHeld(p, binding, *a.type);
        if (held.valid()) a.type = p.types_.type(held);
        return held.valid();
    }
    DepExpr named;
    named.op = DepExpr::TemplateParam, named.index = a.paramIndex;
    if (a.expr != nullptr ? !boundWorth(p, binding, *a.expr, a.value) : a.isParam && !boundWorth(p, binding, named, a.value)) return false;
    a.expr = nullptr, a.isParam = a.dependentValue = false;
    return true;
}

// The value of an argument's expression under the binding, by [expr.const]'s operators over the pairs' values; false for any other form.
bool Typer::boundWorth(const Parser &p, const std::string &binding, const DepExpr &e, long long &out) {
    const Templates::Substituted &pairs = p.tmpl_.bound_.at(binding).s;
    if (e.op == DepExpr::Literal) return out = e.value, !e.floating;
    if (e.op == DepExpr::TemplateParam) {
        const bool member = pairs.members.count(e.index) != 0;
        if (!member && (e.index < 0 || static_cast<std::size_t>(e.index) >= pairs.values.size())) return false;
        return out = member ? pairs.members.at(e.index) : pairs.values[static_cast<std::size_t>(e.index)], true;
    }
    if (e.op == DepExpr::QualifiedParamName && !e.code.empty()) return p.tmpl_.enumeratorMade(pairs, e.code, &out);
    if (e.op == DepExpr::SizeofType) {
        const TypeId of = boundMeasured(p, binding, TypeTable::id(e.type));
        if (!of.valid() || !p.types_.type(of)->isComplete()) return false;
        return out = p.types_.type(of)->size(p.target_), true;
    }
    // cx-m87ao: `const int k = sizeof(T)`, the local's worth as the parser casts it: its operand's value in that integer type ([conv.integral])
    if ((e.op == DepExpr::StaticCast || e.op == DepExpr::Cast) && e.kids.size() == 1 && e.type != nullptr && e.type->isInteger() && !p.dependentType(e.type))
        return boundWorth(p, binding, *e.kids[0], out) && (out = p.constant_.narrowTo(out, e.type), true);
    if (e.op != DepExpr::Operator || e.kids.empty() || e.kids.size() > 3) return false;
    std::vector<long long> v(3, 0);
    for (std::size_t k = 0; k < e.kids.size(); k++)
        if (!boundWorth(p, binding, *e.kids[k], v[k])) return false;
    const std::string &c = e.code;
    if (e.kids.size() == 3) return out = v[0] != 0 ? v[1] : v[2], c == "qu";
    if (e.kids.size() == 1) return out = c == "ng" ? -v[0] : c == "nt" ? v[0] == 0 : v[0], c == "ng" || c == "nt" || c == "ps";
    if ((c == "dv" || c == "rm") && v[1] == 0) return false;
    static const std::string codes[] = { "pl", "mi", "ml", "eq", "ne", "lt", "gt", "le", "ge", "aa", "oo" };
    const long long worth[] = { v[0] + v[1], v[0] - v[1], v[0] * v[1], v[0] == v[1], v[0] != v[1], v[0] < v[1], v[0] > v[1], v[0] <= v[1], v[0] >= v[1],
                                v[0] != 0 && v[1] != 0, v[0] != 0 || v[1] != 0 };
    for (std::size_t k = 0; k < sizeof codes / sizeof codes[0]; k++)
        if (c == codes[k]) return out = worth[k], true;
    return out = c == "dv" ? v[0] / (v[1] == 0 ? 1 : v[1]) : v[0] % (v[1] == 0 ? 1 : v[1]), c == "dv" || c == "rm";
}

// `sizeof(T[N][2])`: the element's size times its bounds, a parameter's of the binding or a literal as typed on the tree; -1 for no such type-id.
long long Typer::boundExtents(const Parser &p, const std::string &binding, const TypedTree &tree, TypedId t, const Type &z, std::uint32_t c) {
    if (binding.empty() || (c == 0 && !z.isArray())) return -1;
    if (!z.isArray()) {     // the element
        const TypeId of = c == tree.node(t).count + 1 ? boundMeasured(p, binding, TypeTable::id(&z)) : TypeId();
        return of.valid() && p.types_.type(of)->isComplete() ? p.types_.type(of)->size(p.target_) : -1;
    }
    const std::uint32_t at = c == 0 ? 1 : c;     // the next bound's node, counted from one
    const std::vector<long long> &values = p.tmpl_.bound_.at(binding).s.values;
    if (z.boundIsExpression()) {     // a local typedef's `[N % 5 + 1]`, by the check's own evaluator, or the type-id's own `char[E + 2]`, a node of it
        long long bound = 0;
        long long in = boundExtents(p, binding, tree, t, *z.pointee(), at);
        if (in < 0 && at <= tree.node(t).count) in = boundExtents(p, binding, tree, t, *z.pointee(), at + 1);
        return in >= 0 && boundWorth(p, binding, *p.types_.boundOf(&z), bound) ? bound * in : -1;
    }
    const std::size_t param = static_cast<std::size_t>(z.boundParam());
    if (z.boundParam() >= 0) {
        const long long in = boundExtents(p, binding, tree, t, *z.pointee(), at);
        return param < values.size() && in >= 0 ? values[param] * in : -1;
    }
    if (at > tree.node(t).count) return -1;
    const TypedNode &b = tree.node(tree.child(t, at - 1));
    const long long in = boundExtents(p, binding, tree, t, *z.pointee(), at + 1);
    return p.syntaxTree_.node(b.syntax).kind == syntax::Kind::IntLit && b.folded.has && in >= 0 ? b.folded.value * in : -1;
}

// The members of the pack a `sizeof...(name)` text names in the specialization `binding`, its own pack counted and not
// Substituted::packSizes; -1 where it is no pack parameter of it.
long long Typer::boundCount(const Parser &p, const std::string &binding, const std::string &text) {
    const std::size_t at = text.compare(0, 9, "sizeof...") == 0 ? text.find_first_not_of("( ", 9) : std::string::npos;
    if (at == std::string::npos) return -1;
    const auto b = p.tmpl_.bound_.find(binding);
    if (b != p.tmpl_.bound_.end()) {
        const auto own = b->second.ownPacks.find(text.substr(at, text.find_first_of(") ", at) - at));
        if (own != b->second.ownPacks.end()) return static_cast<long long>(own->second);
    }
    std::string owner;     // a member's: its class's packs
    for (const Signature &f : p.lookup_.functions_) if (f.symbol == binding) owner = f.owner;
    for (const Specialization &sp : p.tmpl_.specializations_)
        for (std::size_t q = 0; (sp.isClass ? !owner.empty() && sp.key == owner : sp.symbol == binding) && q < sp.params.size() && q < sp.packs.size(); q++) {
            const std::size_t end = at + sp.params[q].name.size();
            if (sp.params[q].isPack && text.compare(at, end - at, sp.params[q].name) == 0 && (end >= text.size() || text[end] == ')' || text[end] == ' '))
                return static_cast<long long>(sp.packs[q].size());
        }
    return -1;
}

// **The copy held against its source** (M3b.0): the record, cast type, folded value and literal token the Typer put on
// typed node `t` against the parser's maps for its syntax node - what is missing, or copied differently, by name.
std::string Typer::recordDiffers(const Parser &p, const TypedTree &tree, TypedId t, const std::string &binding) {
    const TypedNode &n = tree.node(t);
    const std::uint32_t id = n.syntax.v;
    std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator pr = p.resolutions_.find(id);
    if (elidedLocal(p, binding, n.syntax)) pr = p.resolutions_.end();
    // A static local's `var` carries a record the parser's maps keep as declaredLocals_ (M3b.1), not as a resolution.
    if (pr == p.resolutions_.end() && n.resolved != 0 && p.syntaxTree_.node(n.syntax).kind == syntax::Kind::Var) return std::string();
    // A bound class's member the read has no record of: the Typer's (boundMember), held against the replay's by typedApart.
    if (pr == p.resolutions_.end() && n.resolved != 0 && !binding.empty() && p.syntaxTree_.node(n.syntax).kind == syntax::Kind::Member) return std::string();
    // `(T)v` to v's own type under a binding: its operand's record (Typer::record), held against the replay's by typedApart.
    const TypedId operand = n.count == 1 ? tree.child(t, 0) : TypedId();
    if (pr == p.resolutions_.end() && n.resolved != 0 && !binding.empty() && p.syntaxTree_.node(n.syntax).kind == syntax::Kind::Cast &&
        operand.valid() && tree.node(operand).resolved != 0 && tree.resolution(t).what == tree.resolution(operand).what &&
        tree.resolution(t).serial == tree.resolution(operand).serial && tree.resolution(t).symbol == tree.resolution(operand).symbol)
        return std::string();
    const Resolution applied = appliedRecord(p, binding, n.syntax);
    if (applied.what != Resolution::None)
        return n.resolved != 0 && tree.resolution(t).what == applied.what && tree.resolution(t).type == applied.type && tree.resolution(t).symbol.empty() &&
               tree.resolution(t).hasThis == applied.hasThis && tree.resolution(t).indirect == applied.indirect ? std::string()
                                                                                                                : "the record of the pointer to member applied";
    if (!binding.empty() && p.tmpl_.bound_.at(binding).addresses.count(id) != 0) {     // `&C<T>::f`: Templates::scopedAddress's
        const Resolution want = addressOf(p, p.tmpl_.bound_.at(binding).addresses.at(id));
        return n.resolved != 0 && tree.resolution(t).what == want.what && tree.resolution(t).symbol == want.symbol &&
               tree.resolution(t).type == want.type ? std::string() : "the address the instantiation named";
    }
    if (!binding.empty() && p.tmpl_.bound_.at(binding).enumerators.count(id) != 0) {     // `T::e`: Templates::substShape's
        const auto &e = p.tmpl_.bound_.at(binding).enumerators.at(id);
        return n.resolved != 0 && tree.resolution(t).what == Resolution::Enumerator && tree.resolution(t).value == e.first &&
               tree.resolution(t).type == TypeTable::id(e.second) ? std::string() : "the enumerator the instantiation named";
    }
    if (!binding.empty() && p.tmpl_.bound_.at(binding).through.count(id) != 0) {     // cx-m87av: `B<T>::m`, boundCall's
        const Templates::ThroughThis &m = p.tmpl_.bound_.at(binding).through.at(id);
        return n.resolved != 0 && tree.resolution(t).what == Resolution::Member && tree.resolution(t).serial == m.offset &&
               p.types_.type(tree.resolution(t).type) == m.type && p.types_.type(tree.resolution(t).owner) == m.owner ? std::string() : "the member the instantiation named";
    }
    if (!binding.empty() && pr == p.resolutions_.end() && p.tmpl_.bound_.at(binding).statics.count(id) != 0) {     // cx-m87ar: `T::s`, boundCall's
        const Type::StaticMember &sm = p.tmpl_.bound_.at(binding).statics.at(id);
        return n.resolved != 0 && tree.resolution(t).what == Resolution::StaticMember && tree.resolution(t).symbol == sm.symbol &&
               p.types_.type(tree.resolution(t).type) == sm.type && tree.resolution(t).serial == -1 ? std::string() : "the static member the instantiation named";
    }
    if (!binding.empty() && p.tmpl_.bound_.at(binding).plains.count(id) != 0) {     // `__sort_less<T>()`: memberTypeTemporary's plain temporary
        const syntax::Kind k = p.syntaxTree_.node(n.syntax).kind;     // a Cast's: `C(c)` copied by its bytes, as boundCall records it
        return n.resolved != 0 && tree.resolution(t).what == (k == syntax::Kind::Call || k == syntax::Kind::Cast ? Resolution::Temporary : Resolution::TypeName) &&
               p.types_.type(tree.resolution(t).type) == p.tmpl_.bound_.at(binding).plains.at(id) ? std::string() : "the plain temporary the instantiation named";
    }
    // Under a binding, a dependent-name call's record and its callee's are the ones the instantiation chose (dependentCall).
    const bool chosen = !binding.empty() && p.tmpl_.bound_.at(binding).calls.count(id) != 0;
    // `o.fp(x)` under a binding: the read's record is no record, and record left it unset (pointerCall).
    if (!chosen && n.resolved == 0 && pointerCall(p, binding, n.syntax)) pr = p.resolutions_.end();
    const Resolution through = chosen ? Resolution() : pointerCallRecord(p, binding, n.syntax);
    if (through.what != Resolution::None && (n.resolved == 0 || tree.resolution(t).what != through.what || tree.resolution(t).type != through.type ||
                                             !tree.resolution(t).symbol.empty() || tree.resolution(t).hasThis || !tree.resolution(t).indirect))
        return "the record of the call through the pointer";
    if (through.what != Resolution::None) pr = p.resolutions_.end();
    if (chosen) {
        const Signature &f = p.lookup_.functions_[p.tmpl_.bound_.at(binding).calls.at(id)];
        const std::size_t c = p.tmpl_.bound_.at(binding).calls.at(id);
        const bool made = p.tmpl_.boundTemporary(c) != nullptr;     // R5-e: Temporary and TypeName, the class
        if (p.syntaxTree_.node(n.syntax).kind == syntax::Kind::Var) {     // a class local's constructor: boundCall's Var record
            if (n.resolved == 0 || tree.resolution(t).what != Resolution::Call || tree.resolution(t).symbol != f.symbol ||
                p.declaredLocals_.count(id) == 0 || tree.resolution(t).serial != p.declaredLocals_.at(id).serial)
                return "the record the instantiation chose";
        } else if (n.resolved == 0 || tree.resolution(t).what != boundWhat(p, n.syntax, c) || tree.resolution(t).symbol != f.symbol ||
            p.types_.type(tree.resolution(t).type) != (made ? p.tmpl_.boundTemporary(c) : p.tmpl_.chosenType(binding, id)) ||
            tree.resolution(t).hasThis != (p.tmpl_.bound_.at(binding).members.count(id) != 0))
            return "the record the instantiation chose";
    }
    if (!chosen && through.what == Resolution::None && (pr != p.resolutions_.end()) != (n.resolved != 0)) return "the record";
    if (!chosen && through.what == Resolution::None && n.resolved != 0) {
        const Resolution &r = tree.resolution(t);
        // Under a binding (M8.2's read, no replay) the parser's record names the pattern's parameters, the typed tree its types.
        const bool value = pr->second.what == Parser::Resolved::Value;
        const TypeId want = classNewType(p, binding, id, madeValueType(p, binding, id, TypeTable::id(binding.empty() ? pr->second.type
            : value ? p.tmpl_.valueUnder(p.tmpl_.bound_.at(binding).s, pr->second.type) : p.tmpl_.substitute(p.tmpl_.bound_.at(binding).s, pr->second.type).type)));
        const bool ac = pr->second.what == Parser::Resolved::Local && p.dependentType(p.types_.type(want)) && autoType(p, binding, n.syntax) != nullptr;
        const TypeId wanted = ac ? TypeTable::id(autoType(p, binding, n.syntax)) : want;     // m8r5k47: the record's auto local
        const bool folded = !binding.empty() && p.tmpl_.bound_.at(binding).values.count(id) != 0;
        const bool st = !binding.empty() && p.tmpl_.bound_.at(binding).statics.count(id) != 0;     // m8r5e14: the made class's static
        const Type::StaticMember sm = st ? p.tmpl_.bound_.at(binding).statics.at(id) : Type::StaticMember();
        if (r.what != pr->second.what || p.types_.type(r.type) != p.types_.type(wanted) ||
            p.types_.type(r.owner) != (binding.empty() ? pr->second.owner : p.tmpl_.substitute(p.tmpl_.bound_.at(binding).s, pr->second.owner).type) ||
            r.symbol != (st ? sm.symbol : binding.empty() ? pr->second.symbol : pr->second.what == Parser::Resolved::Local ? p.tmpl_.localUnder(binding, pr->second.symbol)
                                             : p.tmpl_.symbolUnder(pr->second.symbol, binding)) ||
            r.serial != (st ? (sm.folded ? 1 : -1) : binding.empty() || pr->second.what != Parser::Resolved::Member ? pr->second.serial
                         : p.tmpl_.offsetUnder(p.tmpl_.bound_.at(binding).s, p.tmpl_.memberOwner(p.tmpl_.bound_.at(binding), pr->second.owner, p.syntaxTree_.text(n.syntax)),
                                               p.syntaxTree_.text(n.syntax), pr->second.serial)) ||
            r.value != (st ? sm.value : folded ? Templates::foldedOf(p.tmpl_.bound_.at(binding).values.at(id)) : pr->second.value) || r.isConst != pr->second.isConst || r.isThreadLocal != pr->second.isThreadLocal ||
            r.viaWrapper != pr->second.viaWrapper || r.isVolatile != pr->second.isVolatile ||
            r.hasThis != pr->second.hasThis || r.indirect != pr->second.indirect || r.vslot != pr->second.vslot || r.name != pr->second.name)
            return "the record's fields";
    }
    const std::pair<TypeId, bool> to = p.tmpl_.castRecord(id, binding);
    // The record's xvalue is the node's; a cast the record calls none, to no `T &&`, is none on the node either.
    if (n.castType != to.first || (to.second && n.category != ValueCategory::Xvalue) ||
        (!to.second && n.castType.valid() && !p.types_.type(n.castType)->isRValueReference() && n.category == ValueCategory::Xvalue))
        return "the cast's type";
    const auto k = p.keywordValues_.find(id);
    const bool sized = !binding.empty() && (p.tmpl_.sizedUnder(p.tmpl_.bound_.at(binding).s, n.syntax) != nullptr ||     // record's R5-l fold
                                            p.tmpl_.bound_.at(binding).s.packSizes.count(n.syntax.v) != 0);
    if (k != p.keywordValues_.end() && !sized &&
        (!n.folded.has || n.folded.value != k->second.first || p.types_.type(n.folded.type) != k->second.second))
        return "the folded value";
    // The value `sized` leaves out, held to the binding's own type or pack (M8.6: this check stands without the replay).
    const bool counts = !binding.empty() && p.syntaxTree_.node(n.syntax).kind == syntax::Kind::Sizeof;
    const auto over = counts ? p.sizeofTypes_.find(id) : p.sizeofTypes_.end();
    TypeId measured = over != p.sizeofTypes_.end() ? boundMeasured(p, binding, TypeTable::id(over->second)) : TypeId();
    if (!measured.valid() && over != p.sizeofTypes_.end() && operand.valid()) measured = TypeTable::id(tree.node(operand).type);     // `sizeof(x + 1)`: as typed here
    const bool known = measured.valid() && (p.types_.type(measured)->isPointer() ||     // `T *` is any pointer
                                            (!p.dependentType(p.types_.type(measured)) && p.types_.type(measured)->isComplete()));
    const long long listed = over != p.sizeofTypes_.end() ? boundExtents(p, binding, tree, t, *over->second, 0) : -1;     // `sizeof(T[N])`
    const bool aligned = counts && p.syntaxTree_.text(n.syntax).compare(0, 7, "alignof") == 0;     // cx-m87am: never an array's
    const long long worth = listed >= 0 ? listed : known && aligned ? p.types_.type(measured)->align(p.target_) : known ? p.types_.type(measured)->size(p.target_) : counts ? boundCount(p, binding, p.syntaxTree_.text(n.syntax)) : -1;
    if (sized && worth < 0) return "a size the binding holds no source for";
    if (worth >= 0 && (!n.folded.has || n.folded.value != worth || p.types_.type(n.folded.type) != p.types_.get(p.target_.sizeType())))
        return "the size under the binding";
    const auto lit = p.literalTokens_.find(id);
    if ((lit != p.literalTokens_.end()) != (n.literal != 0)) return "the literal's token";
    if (n.literal != 0 && tree.literal(t).pos != lit->second.token.pos) return "the literal's token";
    return std::string();
}

TypeId Typer::declaredReturn(syntax::NodeId fn) const {
    return p_.declaredReturns_.count(fn.v) != 0 ? TypeTable::id(p_.declaredReturns_.at(fn.v)) : TypeId();
}

bool Typer::wrappedBody(const std::string &symbol) const { return p_.wrappedBodies_.count(symbol) != 0; }
bool Typer::plainFunctionTry(const std::string &symbol) const { return p_.plainFunctionTries_.count(symbol) != 0; }
bool Typer::ctorTry(const std::string &symbol) const { return p_.ctorTries_.count(symbol) != 0; }

bool Typer::noexceptWrap(const std::string &symbol) const { return p_.noexceptWraps_.count(symbol) != 0; }

std::string Typer::specFilter(const std::string &symbol) const {
    const auto s = p_.specFilters_.find(symbol);
    return s == p_.specFilters_.end() ? std::string() : s->second;
}
int Typer::dynamicCast(syntax::NodeId cast, std::string &src, std::string &dst) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;
    const auto b = under.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(under);
    if (b != p_.tmpl_.bound_.end() && p_.dynCastWaits_.count(cast.v) != 0) {
        Templates::DynCast facts = Templates::DynCast();
        const std::string why = p_.tmpl_.dynCastUnder(cast, b->second.s, b->second.calls, b->second.members, &facts);
        src = facts.src, dst = facts.dst;
        return why.empty() ? facts.kind : 0;
    }
    const auto d = p_.dynCastFacts_.find(cast.v);
    if (d == p_.dynCastFacts_.end()) return 0;
    src = d->second.src;
    dst = d->second.dst;
    return d->second.kind;
}

bool Typer::typeidSymbol(syntax::NodeId id, std::string &symbol) const {
    const std::unordered_map<std::uint32_t, std::string>::const_iterator i = p_.typeidFacts_.find(id.v);
    if (i == p_.typeidFacts_.end()) return false;
    symbol = i->second;
    return true;
}

bool Typer::memberZeroed(const std::string &ctor, const std::string &member) const {
    const std::map<std::string, Parser::MemberBuilt>::const_iterator i = p_.memberBuilt_.find(ctor + "|" + member + "|0");
    return i != p_.memberBuilt_.end() && i->second.zeroed;
}

std::string Typer::unnamedCaught(syntax::NodeId handler) const {
    const auto c = p_.unnamedCaught_.find(handler.v);
    return c == p_.unnamedCaught_.end() ? std::string() : c->second;
}

bool Typer::microsoftUnnamedCaught(syntax::NodeId handler, std::string &descriptor, bool &byRef, bool &isConst) const {
    const auto c = p_.msUnnamedCaught_.find(handler.v);
    if (c == p_.msUnnamedCaught_.end()) return false;
    descriptor = c->second.descriptor;
    byRef = c->second.byRef;
    isConst = c->second.isConst;
    return true;
}

// A conversion the read left unchecked, its side waiting for the arguments: a scoped enumeration converts only by a cast,
// in either direction ([dcl.enum]/10), and a pointer to no pointer of another type (pointerTaken), as in the replay's convertNode.
void Typer::scopedCheck(syntax::NodeId id, TypeId from) const {
    const auto c = p_.scopedChecks_.find(id.v);
    if (c == p_.scopedChecks_.end() || !from.valid()) return;
    const TypeId to = bound(TypeTable::id(c->second));
    if (p_.scopedNewValues_.count(id.v) != 0 && p_.types_.type(to)->unqualified()->isStructOrUnion()) return;
    if (p_.types_.type(from)->isReference()) from = TypeTable::id(p_.types_.type(from)->referent());
    if (p_.dependentType(p_.types_.type(from)) || p_.dependentType(p_.types_.type(to)) || p_.types_.type(to)->isReference()) return;
    const TypeId f = TypeTable::id(p_.types_.type(from)->unqualified()), t = TypeTable::id(p_.types_.type(to)->unqualified());
    if (f != t && (p_.types_.type(f)->isScopedEnumeration() || p_.types_.type(t)->isScopedEnumeration()))
        p_.refuseScopedConversion(p_.types_.type(from), p_.types_.type(to), p_.syntaxTree_.node(id).loc);
    if (!pointerTaken(from, t))
        p_.src_.fail(p_.syntaxTree_.node(id).loc, "'" + p_.types_.type(to)->describe() + "' is wanted and this is '" +
                     p_.decayedType(p_.types_.type(from))->describe() + "' - a cast says you meant it");
}

// cx-m87u: whether a pointer or an array converts to pointer `to`, answered no only where nothing converts it: a const dropped
// at the first level, or pointees apart that are no class, void or function ([conv.ptr], [conv.qual]).
bool Typer::pointerTaken(TypeId from, TypeId to) const {
    TypeId a = TypeTable::id(p_.decayedType(p_.types_.type(from))->unqualified()), b = TypeTable::id(p_.types_.type(to)->unqualified());
    if (!p_.types_.type(a)->isPointer() || !p_.types_.type(b)->isPointer() || a == b) return true;
    if (p_.types_.type(a)->pointee()->innermostElement()->isConst() && !p_.types_.type(b)->pointee()->innermostElement()->isConst()) return false;
    for (;;) {
        const Type &f = *p_.types_.type(a), &t = *p_.types_.type(b);
        if (&f == &t) return true;
        const bool levels = f.isPointer() && t.isPointer(), extents = f.isArray() && t.isArray() && f.length() == t.length();
        if (!levels && !extents)
            return f.isStructOrUnion() || t.isStructOrUnion() || t.isVoid() || f.isFunction() || t.isFunction() ||
                   f.isMemberPointer() || t.isMemberPointer();
        a = TypeTable::id(f.pointee()->unqualified()), b = TypeTable::id(t.pointee()->unqualified());
    }
}

int Typer::scopedBody(syntax::NodeId fn) const {
    const std::map<std::uint32_t, int>::const_iterator i = p_.scopedFunctions_.find(fn.v);
    return i != p_.scopedFunctions_.end() ? i->second : 0;
}

bool Typer::isConstructor(syntax::NodeId fn) const { return p_.constructorNodes_.count(fn.v) != 0; }


void Typer::emitInto(Program &program) { p_.current_ = &program; }

std::string Typer::typeInfoSymbol(TypeId t) const {
    std::string why;
    const std::string sym = p_.classes_.typeInfoSymbolFor(p_.types_.type(t), 0, &why);
    // A class whose key function is another unit's gets its type_info from there, as parse() leaves it.
    if (p_.current_ != nullptr) p_.classes_.pruneExternalVtables(*p_.current_);
    return sym;
}
std::string Typer::microsoftThrowInfo(TypeId t) const {
    const Type &thrown = *p_.types_.type(t)->unqualified();
    MicrosoftThrow names;
    std::string why;
    if (!microsoftThrowNames(&thrown, thrown.size(p_.target_), &names, &why)) return std::string();
    microsoftThrowFinish(&names);
    for (std::size_t i = 0; i < p_.current_->module.data.msThrows.size(); i++)
        if (p_.current_->module.data.msThrows[i].info == names.info && p_.current_->module.data.msThrows[i].thrown) return names.info;
    return std::string();
}

bool Typer::microsoftCatchDescriptor(TypeId t, std::string &descriptor, bool &isConst) const {
    const Type &caught = *p_.types_.type(t)->unqualified();
    MicrosoftThrow names;
    std::string why;
    if (!microsoftThrowNames(&caught, caught.size(p_.target_), &names, &why)) return false;
    microsoftThrowFinish(&names);
    for (std::size_t i = 0; i < p_.current_->module.data.msThrows.size(); i++)
        if (p_.current_->module.data.msThrows[i].descriptor == names.descriptor) { descriptor = names.descriptor; isConst = names.isConst; return true; }
    return false;
}

bool Typer::constructed(TypeId cls) const { return p_.hasConstructors(p_.types_.type(cls)->unqualified()->tag()); }

bool Typer::guardedStatic(const std::string &symbol) const { return p_.guardedStatics_.count(symbol) != 0; }

// Parser::ListBuilt's elements with their types as handles - the record's type a parameter, Parser's being private.
template <class Record> void Typer::copyListBuilt(const Record &r, ListBuilt &out) const {
    out.elems.clear();
    for (std::size_t i = 0; i < r.elems.size(); i++) {
        ListElement e;
        e.first = r.elems[i].first;
        e.count = r.elems[i].count;
        e.symbol = r.elems[i].symbol;
        e.signature = TypeTable::id(r.elems[i].signature);
        e.bytes = r.elems[i].bytes;
        e.zeroed = r.elems[i].zeroed;
        e.defaulted = r.elems[i].defaulted;
        e.braced = r.elems[i].braced;
        e.list = r.elems[i].list;
        out.elems.push_back(e);
    }
    out.tail = r.tail;
    out.members = r.members;
    out.defaults.clear();
    for (const std::pair<MemberAt, syntax::NodeId> &d : r.defaults) {
        const std::unordered_map<std::uint32_t, TypedId>::const_iterator t = aggregateDefaults_.find(d.second.v);
        out.defaults.push_back(std::make_pair(d.first, t != aggregateDefaults_.end() ? t->second : TypedId()));
    }
    out.tailSig = TypeTable::id(r.tailSig);
    out.tailZeroed = r.tailZeroed;
    out.tailDefaulted = r.tailDefaulted;
}

bool Typer::listBuilt(syntax::NodeId node, ListBuilt &out) const {
    const std::unordered_map<std::uint32_t, Parser::ListBuilt>::const_iterator i = p_.listBuilt_.find(node.v);
    if (i != p_.listBuilt_.end()) { copyListBuilt(i->second, out); return true; }
    const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator l = p_.localBuilt_.find(node.v);
    const std::uint32_t at = l != p_.localBuilt_.end() && l->second.listOf != nullptr ? l->second.listPos : p_.syntaxTree_.node(node).loc;
    const std::map<std::uint32_t, Parser::ListBuilt>::const_iterator b = p_.listsAt_.find(at);
    if (b == p_.listsAt_.end()) return false;
    copyListBuilt(b->second, out);
    return true;
}

bool Typer::staticGuard(const std::string &symbol, StaticGuard &out) const {
    const auto g = p_.staticGuards_.find(symbol);
    if (g == p_.staticGuards_.end() || g->second.guard.empty()) return false;
    copyStaticGuard(g->second, out);
    return true;
}

// The init function's objects, or __tls_init's, as the parser pushed their statements; a namespace-scope `var` is typed as a root of its own.
bool Typer::dynamicInits(std::vector<DynamicInit> &out, bool tls) {
    std::size_t statements = 0;
    for (const Parser::DynamicInit &d : p_.dynInits_) {
        if (d.tls != tls) continue;
        if (!d.var.valid() || d.symbol.empty()) return false;
        DynamicInit e;
        e.var = typeFunction(d.var);
        e.symbol = d.symbol;
        const auto once = p_.dynInitOnce_.find(d.symbol);
        if (once != p_.dynInitOnce_.end()) e.once = once->second;
        const auto g = p_.staticGuards_.find(d.symbol);
        if (g != p_.staticGuards_.end()) copyStaticGuard(g->second, e.built);
        out.push_back(e);
        statements += d.statements;
    }
    return statements == (tls ? p_.tlsInitStatements_ : p_.dynInitStatements_);
}

template <class Record> void Typer::copyStaticGuard(const Record &r, StaticGuard &out) const {
    copyListBuilt(r.elements, out.elements);
    out.listOf = TypeTable::id(r.listOf);
    out.guard = r.guard;
    out.ctor = r.ctor;
    out.helper = r.helper;
    out.ctorSig = TypeTable::id(r.ctorSig);
    out.aborts = r.aborts;
    out.built = r.built;
    out.defaulted = r.defaulted;
    out.zeroed = r.zeroed;
    out.copied = r.copied;
    out.list = r.list;
    out.registered = r.registered;
    out.vectorLoop = r.vectorLoop;
    out.array = r.array;
    out.laid = r.laid;
    out.temporary = r.temporary;
    out.temporaryHelper = r.temporaryHelper;
}

bool Typer::defaultInit(TypeId cls, const std::string &member) const {
    return p_.memberInit_.count(p_.types_.type(cls)->unqualified()->tag() + "::" + member) != 0;
}

void Typer::typeMemberDefaults(const std::string &ctor) {
    const std::string from = ctor + "|";
    // cx-m87bz: an implicit constructor's initialisers made from the read are typed, and lowered, under its class's binding.
    const bool made = p_.tmpl_.implicitMade_.count(ctor) != 0;
    if (made) lowered_ = ctor;
    else if (p_.tmpl_.implicitMade_.count(lowered_) != 0) lowered_.clear();
    for (std::map<std::string, syntax::NodeId>::const_iterator i = p_.memberDefaults_.lower_bound(from);
         i != p_.memberDefaults_.end() && i->first.compare(0, from.size(), from) == 0; ++i) {
        scopes_.assign(1, std::unordered_map<std::string, Declared>());
        if (made && i->first[from.size()] != '^') binding_ = ctor;
        memberDefaults_[i->first] = node(i->second);
        binding_.clear();
    }
    scopes_.clear();
}

void Typer::typeAggregateDefaults() {
    for (const syntax::NodeId e : p_.aggregateDefaultNodes_)
        if (aggregateDefaults_.count(e.v) == 0) aggregateDefaults_[e.v] = typeExpression(e);
}

TypedId Typer::memberDefault(const std::string &ctor, const std::string &member) const {
    const std::map<std::string, TypedId>::const_iterator i = memberDefaults_.find(ctor + "|" + member);
    return i == memberDefaults_.end() ? TypedId() : i->second;
}

bool Typer::newFacts(syntax::NodeId id, TypedId typed, NewFacts &out) const {
    const std::unordered_map<std::uint32_t, NewFacts>::const_iterator b = boundNew_.find(typed.v);
    if (typed.valid() && b != boundNew_.end()) return out = b->second, true;
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator f = p_.newFacts_.find(id.v);
    if (f == p_.newFacts_.end() || f->second.made == nullptr) return false;
    out.symbol = f->second.symbol;
    out.why = f->second.why;
    out.made = f->second.made->id();
    out.array = f->second.array;
    out.placed = f->second.placed;
    out.init = f->second.init;
    out.ctor = f->second.ctor;
    if (f->second.ctorSig != nullptr) out.ctorSig = f->second.ctorSig->id();
    out.ctorZero = f->second.ctorZero;
    out.ctorDefaulted = f->second.ctorDefaulted;
    out.bytesCopied = f->second.bytesCopied;
    out.vectorLoop = f->second.vectorLoop;
    out.release = f->second.release;
    out.dtor = f->second.dtor;
    if (f->second.dtorSig != nullptr) out.dtorSig = f->second.dtorSig->id();
    out.dslot = f->second.dslot;
    out.nothrow = f->second.nothrow;
    out.cookie = f->second.cookie;
    out.allocSig = TypeTable::id(f->second.allocSig);
    out.userArgs = f->second.userArgs;
    copyListBuilt(f->second.list, out.list);
    return true;
}

bool Typer::caughtCopy(syntax::NodeId handler, std::string &symbol, TypeId &signature) const {
    const std::map<std::uint32_t, Parser::MemberBuilt>::const_iterator i = p_.caughtCopy_.find(handler.v);
    if (i == p_.caughtCopy_.end() || i->second.symbol.empty() || i->second.signature == nullptr) return false;
    symbol = i->second.symbol;
    signature = TypeTable::id(i->second.signature);
    return true;
}

bool Typer::rangeCalls(syntax::NodeId id, Resolution &begin, Resolution &end, std::vector<Resolution> &iter) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // R5: a made body's range over a dependent object
    const std::map<std::string, Templates::Bound>::const_iterator b = under.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(under);
    if (b != p_.tmpl_.bound_.end() && b->second.ranges.count(id.v) != 0) {
        const Templates::RangeMade &m = b->second.ranges.at(id.v);
        begin = end = Resolution();
        begin.what = end.what = Resolution::Call, begin.hasThis = end.hasThis = true;
        begin.symbol = p_.lookup_.functions_[m.begin].symbol, begin.type = TypeTable::id(m.beginType);
        end.symbol = p_.lookup_.functions_[m.end].symbol, end.type = TypeTable::id(m.endType);
        iter.clear();
        return true;
    }
    const std::unordered_map<std::uint32_t, Parser::RangeCalls>::const_iterator i = p_.rangeCalls_.find(id.v);
    if (i == p_.rangeCalls_.end() || i->second.begin >= p_.resolvedTable_.size() || i->second.end >= p_.resolvedTable_.size())
        return false;
    begin = copied(p_.resolvedTable_[i->second.begin]);
    end = copied(p_.resolvedTable_[i->second.end]);
    iter.clear();
    const std::uint32_t ops[3] = { i->second.ne, i->second.deref, i->second.inc };     // a class iterator's, in that order
    if (ops[0] != 0 && ops[1] != 0 && ops[2] != 0)
        for (std::uint32_t k : ops) iter.push_back(k < p_.resolvedTable_.size() ? copied(p_.resolvedTable_[k]) : Resolution());
    return true;
}

bool Typer::temporaryBuilt(syntax::NodeId id, std::string &symbol, TypeId &signature, bool &zeroFirst) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // the lowering asks once the body is typed
    if (!under.empty() && p_.tmpl_.bound_.at(under).calls.count(id.v) != 0 &&
        p_.tmpl_.boundTemporary(p_.tmpl_.bound_.at(under).calls.at(id.v)) != nullptr) {     // R5-e: the constructor, `this` first
        const std::size_t f = p_.tmpl_.bound_.at(under).calls.at(id.v);
        symbol = p_.lookup_.functions_[f].symbol, signature = TypeTable::id(p_.tmpl_.temporarySignature(f));
        zeroFirst = p_.lookup_.functions_[f].implicit && p_.lookup_.functions_[f].params.empty();     // R5-b: `T()`, [dcl.init]/8
        return true;
    }
    const std::unordered_map<std::uint32_t, Parser::TemporaryBuilt>::const_iterator i = p_.temporaryBuilt_.find(id.v);
    // A braced argument's `{}` node has no temporary of its own: the braces' record, by their position.
    const std::map<std::uint32_t, Parser::TemporaryBuilt>::const_iterator b =
        i == p_.temporaryBuilt_.end() && p_.syntaxTree_.node(id).kind == syntax::Kind::Other
            ? p_.bracedBuilt_.find(p_.syntaxTree_.node(id).loc) : p_.bracedBuilt_.end();
    if (i == p_.temporaryBuilt_.end() && b == p_.bracedBuilt_.end()) return false;
    const Parser::TemporaryBuilt &r = i != p_.temporaryBuilt_.end() ? i->second : b->second;
    if (r.symbol.empty() || r.signature == nullptr) return false;
    symbol = r.symbol;
    signature = TypeTable::id(r.signature);
    zeroFirst = r.zeroFirst;
    return true;
}

bool Typer::convertedBuilt(syntax::NodeId id, std::string &symbol, TypeId &signature) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // m8r5e82: a made return's converting constructor
    const std::map<std::string, Templates::Bound>::const_iterator b = under.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(under);
    if (b != p_.tmpl_.bound_.end() && b->second.converts.count(id.v) != 0 && b->second.converts.at(id.v).second->params().size() == 2)
        return symbol = p_.lookup_.functions_[b->second.converts.at(id.v).first].symbol, signature = TypeTable::id(b->second.converts.at(id.v).second), true;
    const std::unordered_map<std::uint32_t, Parser::TemporaryBuilt>::const_iterator i = p_.convertedBuilt_.find(id.v);
    if (i == p_.convertedBuilt_.end() || i->second.symbol.empty() || i->second.signature == nullptr) return false;
    symbol = i->second.symbol;
    signature = TypeTable::id(i->second.signature);
    return true;
}

// A conditional's arm the parser converted to class `c`: the converting constructor it recorded by the arm builds a `c`.
bool Typer::convertedTo(syntax::NodeId arm, const Type &c) const {
    const std::unordered_map<std::uint32_t, Parser::TemporaryBuilt>::const_iterator i = p_.convertedBuilt_.find(arm.v);
    if (i == p_.convertedBuilt_.end() || i->second.signature == nullptr || !i->second.signature->isFunction()) return false;
    return i->second.signature->params().size() == 2 && i->second.signature->params()[0]->pointee()->unqualified() == &c;
}

bool Typer::argumentCopy(syntax::NodeId id, TypeId cls, std::string &symbol, TypeId &signature, bool &elided) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // a made body's `new T(std::forward<P>(p))`: its move
    const std::map<std::string, Templates::Bound>::const_iterator b = under.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(under);
    static const Templates::Copies no;     // and a member call's class temporary by value (Templates::memberCallOn): Bound::inits
    const Templates::Copies &copies = b != p_.tmpl_.bound_.end() ? b->second.inits : no;
    const Templates::Copies::const_iterator own = copies.find(id.v);
    if (own != copies.end() && !Templates::itself(own->second) && (!cls.valid() || p_.types_.type(cls)->unqualified() == own->second.second)) {
        symbol = p_.lookup_.functions_[own->second.first].symbol, signature = TypeTable::id(p_.tmpl_.temporarySignature(own->second.first)), elided = false;
        return true;
    }
    const std::unordered_map<std::uint64_t, Parser::ArgumentCopy>::const_iterator i = p_.argumentCopies_.find(Parser::copyKey(id, cls));
    if (i == p_.argumentCopies_.end() || (!i->second.elided && (i->second.symbol.empty() || i->second.signature == nullptr))) return false;
    symbol = i->second.symbol;
    signature = i->second.signature != nullptr ? TypeTable::id(i->second.signature) : TypeId();
    elided = i->second.elided;
    return true;
}

bool Typer::returnBuilt(syntax::NodeId ret, int &form, std::string &symbol, TypeId &signature) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // R5-f (m8r5f4): a made body's copy, buildReturned's form 4
    if (!under.empty() && p_.tmpl_.bound_.at(under).inits.count(ret.v) != 0 && !Templates::itself(p_.tmpl_.bound_.at(under).inits.at(ret.v))) {
        const std::size_t f = p_.tmpl_.bound_.at(under).inits.at(ret.v).first;     // `T *` first, then what it copies from: as argumentCopy's
        return form = 4, symbol = p_.lookup_.functions_[f].symbol, signature = TypeTable::id(p_.tmpl_.temporarySignature(f)), true;
    }
    if (!under.empty() && p_.tmpl_.bound_.at(under).inits.count(ret.v) != 0) {     // m8r5k46: Templates::inPlaceReturns
        const syntax::Tree &st = p_.syntaxTree_;     // m8r5k48: `return T(...);` a constructor builds there, form 3, else a call's, form 2
        syntax::NodeId v = st.node(ret).count == 1 ? st.child(ret, 0) : syntax::NodeId();
        while (v.valid() && st.node(v).kind == syntax::Kind::Paren && st.node(v).count == 1) v = st.child(v, 0);
        const auto &calls = p_.tmpl_.bound_.at(under).calls;
        const bool built = v.valid() && calls.count(v.v) != 0 && p_.tmpl_.boundTemporary(calls.at(v.v)) != nullptr;
        if (v.valid() && st.node(v).kind == syntax::Kind::Name) return form = 1, true;     // Templates::namedReturn's local
        return form = built ? 3 : 2, true;
    }
    const std::unordered_map<std::uint32_t, Parser::ReturnBuilt>::const_iterator i = p_.returnBuilt_.find(ret.v);
    if (i == p_.returnBuilt_.end() || i->second.form == 0) return false;
    form = i->second.form;
    symbol = i->second.symbol;
    signature = i->second.signature != nullptr ? TypeTable::id(i->second.signature) : TypeId();
    return true;
}

// A by-value parameter is the only other local that reads through its slot's address.
bool Typer::namedReturnLocal(syntax::NodeId var) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // a made body's, Templates::namedReturn's
    if (!under.empty() && p_.tmpl_.bound_.at(under).inits.count(var.v) != 0) return true;
    const std::unordered_map<std::uint32_t, Local>::const_iterator i = p_.declaredLocals_.find(var.v);
    return i != p_.declaredLocals_.end() && i->second.byValueByAddress && !i->second.isParameter;
}

bool Typer::assignCall(syntax::NodeId value, TypedId typed, std::string &symbol, TypeId &signature) const {
    const auto b = boundAssigns_.find(typed.v);
    if (b != boundAssigns_.end()) return symbol = b->second.first, signature = b->second.second, true;
    const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator i = p_.assignCalls_.find(value.v);
    if (i == p_.assignCalls_.end() || i->second.symbol.empty()) return false;
    symbol = i->second.symbol;
    signature = TypeTable::id(i->second.signature);
    return true;
}

// [class.copy]/31 as the parser took it for `T x = f();`: the call claimed the local's slot for its result.
bool Typer::arrowCalls(syntax::NodeId operand, std::vector<Resolution> &out) const {
    const std::map<std::string, Templates::Bound>::const_iterator b = lowered_.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(lowered_);
    if (b != p_.tmpl_.bound_.end() && b->second.arrows.count(operand.v) != 0) {     // a made body's `it->m` (Templates::arrowObjectClass)
        const std::size_t fn = b->second.arrows.at(operand.v).first;
        const TypeId sig = TypeTable::id(b->second.arrows.at(operand.v).second);
        Resolution r;
        r.what = Resolution::Call, r.hasThis = true, r.type = sig;
        r.symbol = p_.lookup_.functions_[fn].symbol;
        r.owner = TypeTable::id(p_.types_.type(sig)->params()[0]->pointee()->unqualified());
        out.assign(1, r);
        return true;
    }
    const std::unordered_map<std::uint32_t, std::vector<std::uint32_t> >::const_iterator i = p_.arrowCalls_.find(operand.v);
    if (i == p_.arrowCalls_.end() || i->second.empty()) return false;
    out.clear();
    for (std::size_t k = 0; k < i->second.size(); k++) out.push_back(copied(p_.resolvedTable_[i->second[k]]));
    return true;
}

bool Typer::conversionCall(syntax::NodeId operand, Resolution &out) const {
    const std::map<std::string, Templates::Bound>::const_iterator b = lowered_.empty() ? p_.tmpl_.bound_.end() : p_.tmpl_.bound_.find(lowered_);
    if (b != p_.tmpl_.bound_.end() && b->second.converts.count(operand.v) != 0) {     // m8r5k29: a made body's `(bool)a` (Templates::classCast)
        out = Resolution();
        out.what = Resolution::Call, out.hasThis = true, out.type = TypeTable::id(b->second.converts.at(operand.v).second);
        out.symbol = p_.lookup_.functions_[b->second.converts.at(operand.v).first].symbol;
        out.owner = TypeTable::id(b->second.converts.at(operand.v).second->params()[0]->pointee()->unqualified());
        return true;
    }
    const std::unordered_map<std::uint32_t, std::uint32_t>::const_iterator i = p_.conversionCalls_.find(operand.v);
    if (i == p_.conversionCalls_.end()) return false;
    out = copied(p_.resolvedTable_[i->second]);
    return true;
}

bool Typer::elidedInto(syntax::NodeId var, syntax::NodeId call) const {
    const std::unordered_map<std::uint32_t, Local>::const_iterator l = p_.declaredLocals_.find(var.v);
    const std::unordered_map<std::uint32_t, Parser::CallSlots>::const_iterator c = p_.callSlots_.find(call.v);
    return l != p_.declaredLocals_.end() && c != p_.callSlots_.end() && c->second.result != 0 && c->second.result == l->second.offset;
}

// Each capture's source `var`, looked up as a name is in the scopes at the lambda, and kept only where it is the
// parser's local - the same slot - for every capture.
void Typer::closureSources(syntax::NodeId id) {
    const std::unordered_map<std::uint32_t, Parser::LambdaFacts>::const_iterator k = p_.lambdaFacts_.find(id.v);
    if (k == p_.lambdaFacts_.end() || !k->second.simple) return;
    std::vector<syntax::NodeId> sources;
    for (const Parser::LambdaCapture &c : k->second.captures) {
        if (c.outerOffset >= 0 || c.constant) { sources.push_back(syntax::NodeId()); continue; }      // through `this`, or a value
        syntax::NodeId decl;
        for (std::size_t i = scopes_.size(); !decl.valid() && i > 0; i--) {
            std::unordered_map<std::string, Declared>::const_iterator it = scopes_[i - 1].find(c.src);
            if (it != scopes_[i - 1].end()) decl = it->second.decl;
        }
        const std::unordered_map<std::uint32_t, Local>::const_iterator l = p_.declaredLocals_.find(decl.v);
        if (!decl.valid() || l == p_.declaredLocals_.end() || l->second.offset != c.srcOffset) return;
        sources.push_back(decl);
    }
    closureSources_[id.v] = sources;
}

bool Typer::closureFacts(syntax::NodeId id, ClosureFacts &out) const {
    const std::unordered_map<std::uint32_t, Parser::LambdaFacts>::const_iterator k = p_.lambdaFacts_.find(id.v);
    const std::unordered_map<std::uint32_t, std::vector<syntax::NodeId> >::const_iterator s = closureSources_.find(id.v);
    if (k == p_.lambdaFacts_.end() || s == closureSources_.end() || k->second.type == nullptr) return false;
    // A made body's: the closure made for its instance (Templates::localClassesMade), each member where that class laid it.
    const std::string &under = binding_.empty() ? lowered_ : binding_;
    const std::map<std::string, Templates::Bound>::const_iterator b = p_.tmpl_.bound_.find(under);
    const auto made = [&](TypeId t) {
        return b == p_.tmpl_.bound_.end() || !t.valid() ? t : TypeTable::id(p_.tmpl_.substitute(b->second.s, p_.types_.type(t), Templates::Keyed).type);
    };
    const TypeId cls = made(TypeTable::id(k->second.type));
    const bool laid = cls != TypeTable::id(k->second.type) && p_.types_.type(cls)->isStructOrUnion();
    const auto at = [&](const std::string &member, int read) {
        return laid && p_.types_.type(cls)->findMember(member) != nullptr ? p_.types_.type(cls)->findMember(member)->offset : read;
    };
    out.closure = cls;
    out.thisOffset = k->second.thisOffset < 0 ? -1 : at(Parser::capturedThis(), k->second.thisOffset);
    out.thisType = made(TypeTable::id(k->second.thisType));
    out.captures.clear();
    for (std::size_t i = 0; i < k->second.captures.size(); i++) {
        ClosureCapture c;
        c.offset = at(k->second.captures[i].member, k->second.captures[i].offset);
        c.type = made(TypeTable::id(k->second.captures[i].type));
        c.source = s->second[i];
        c.outer = k->second.captures[i].outerOffset;
        if (c.outer >= 0) c.outerType = TypeTable::id(k->second.captures[i].srcType);
        c.copy = k->second.captures[i].copy;
        c.copySig = TypeTable::id(k->second.captures[i].copySig);
        c.constant = k->second.captures[i].constant;
        c.value = k->second.captures[i].value;
        out.captures.push_back(c);
    }
    return true;
}

bool Typer::memberBuilt(const std::string &ctor, const std::string &member, std::uint32_t pos, std::string &symbol, TypeId &signature,
                        bool &defaulted) const {
    const std::map<std::string, Parser::MemberBuilt>::const_iterator i = p_.memberBuilt_.find(ctor + "|" + member + "|" + std::to_string(pos));
    const std::string &under = binding_.empty() ? lowered_ : binding_;
    if (i == p_.memberBuilt_.end() && member == "$throw" && !under.empty() && p_.tmpl_.bound_.count(under) != 0 && p_.throwCopy(pos) != nullptr &&
        !p_.throwCopy(pos)->symbol.empty()) {     // a made body's throw: the read's copy (Templates::substShape)
        const Parser::MemberBuilt made = *p_.throwCopy(pos);
        return symbol = made.symbol, signature = TypeTable::id(made.signature), defaulted = made.defaulted, true;
    }
    if (i == p_.memberBuilt_.end() || i->second.symbol.empty()) return false;
    symbol = i->second.symbol;
    signature = TypeTable::id(i->second.signature);
    defaulted = i->second.defaulted;
    return true;
}

bool Typer::vptrStores(const std::string &fn, std::vector<VptrStore> &out) const {
    const std::map<std::string, std::vector<VptrStore> >::const_iterator i = p_.vptrStores_.find(fn);
    if (i == p_.vptrStores_.end()) return false;
    out = i->second;
    return true;
}

std::string Typer::vttSplit(const std::string &symbol) const {
    const std::map<std::string, std::string>::const_iterator i = p_.vttSplit_.find(symbol);
    return i == p_.vttSplit_.end() ? std::string() : i->second;
}

int Typer::baseVtt(const std::string &fn, const std::string &baseTag) const {
    const std::map<std::string, int>::const_iterator i = p_.baseVtt_.find(fn + "|" + baseTag);
    return i == p_.baseVtt_.end() ? -1 : i->second;
}

bool Typer::msVbaseCtor(const std::string &symbol) const { return p_.msVbaseCtors_.count(symbol) != 0; }

bool Typer::msVbaseInit(const std::string &fn, std::vector<VptrStore> &vbptrs, std::vector<std::string> &order) const {
    const std::map<std::string, std::vector<VptrStore> >::const_iterator s = p_.msVbptrs_.find(fn);
    const std::map<std::string, std::vector<std::string> >::const_iterator o = p_.msVbaseOrder_.find(fn);
    if (o == p_.msVbaseOrder_.end()) return false;
    if (s != p_.msVbptrs_.end()) vbptrs = s->second;     // Itanium's C1 and D1 store none and record their order alone (M3b.3)
    order = o->second;
    return true;
}

long long Typer::vbaseOffsetSlot(TypeId cls, TypeId vbase) const {
    return p_.classes_.itaniumVbaseOffsetSlot(p_.types_.type(cls), p_.types_.type(vbase));
}

bool Typer::localBuilt(syntax::NodeId var, std::string &symbol, TypeId &signature, bool &defaulted, bool &zeroed) const {
    const std::string &under = binding_.empty() ? lowered_ : binding_;     // R5-e: the constructor ownedLocal chose, `this` first
    if (!under.empty() && p_.tmpl_.bound_.at(under).calls.count(var.v) != 0 && p_.syntaxTree_.node(var).kind == syntax::Kind::Var) {
        const std::size_t f = p_.tmpl_.bound_.at(under).calls.at(var.v);
        symbol = p_.lookup_.functions_[f].symbol, signature = TypeTable::id(p_.tmpl_.temporarySignature(f)), defaulted = false, zeroed = false;
        return true;
    }
    const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator i = p_.localBuilt_.find(var.v);
    if (i == p_.localBuilt_.end() || i->second.symbol.empty()) return false;
    symbol = i->second.symbol;
    signature = TypeTable::id(i->second.signature);
    defaulted = i->second.defaulted;
    zeroed = i->second.zeroed;
    return true;
}

bool Typer::localList(syntax::NodeId var, TypeId &param, std::uint32_t &count) const {
    const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator i = p_.localBuilt_.find(var.v);
    if (i == p_.localBuilt_.end() || i->second.listOf == nullptr) return false;
    param = TypeTable::id(i->second.listOf);
    count = static_cast<std::uint32_t>(i->second.listCount);
    return true;
}

bool Typer::memberList(const std::string &ctor, const std::string &member, std::uint32_t pos, TypeId &param,
                       std::uint32_t &count) const {
    const auto i = p_.memberLists_.find(ctor + "|" + member + "|" + std::to_string(pos));
    if (i == p_.memberLists_.end()) return false;
    param = TypeTable::id(i->second.first);
    count = static_cast<std::uint32_t>(i->second.second);
    return true;
}

// The destructor of a complete object, as Parser::destructorCall names it: cl's `??_D` for a class with a virtual base.
std::string Typer::destructorSymbol(TypeId cls) const {
    const Type &c = *p_.types_.type(cls)->unqualified();
    if (p_.destructorOf(&c) == nullptr) return std::string();
    if (p_.target_.microsoftNames() && p_.msVbaseClasses_.count(c.tag()) != 0) return vbaseDestructorSymbol(c.tag());
    return p_.destructorOf(&c)->symbol;
}

// A class whose copy or move assignment the parser calls: an `operator=(const double *)` beside it is no copy, [class.copy]/17.
bool Typer::assigned(TypeId cls) const {
    return p_.classes_.copyAssignOf(p_.types_.type(cls)->unqualified()) != nullptr;
}

bool Typer::fromTemplate(const std::string &symbol) const {
    for (std::size_t i = 0; i < p_.lookup_.functions_.size(); i++)
        if (p_.lookup_.functions_[i].symbol == symbol) return p_.lookup_.functions_[i].fromTemplate;
    return false;
}

TypedId Typer::typeBody(syntax::NodeId fn, const std::string &symbol) {
    const std::map<std::string, Templates::Bound>::const_iterator b = p_.tmpl_.bound_.find(symbol);
    lowered_.clear();
    if (b != p_.tmpl_.bound_.end() && fn.v == b->second.read.v) {
        binding_ = symbol;     // step 2's end: no replay, the read typed under the binding is the body
        const TypedId read = typeFunction(fn);
        binding_.clear();
        lowered_ = symbol;
        p_.tmpl_.builtCensus_["substituted with no replay"]++;
        return read;
    }
    if (b != p_.tmpl_.bound_.end()) {
        // Slice 2b: the read typed under the binding; lowered only where it types as the replay does, else the replay, by name.
        const TypedId own = typeFunction(fn);
        binding_ = symbol;
        const TypedId read = typeFunction(b->second.read);
        binding_.clear();
        std::map<int, int> serials;
        std::vector<std::pair<TypedId, TypedId> > locals;
        const std::string apart = typedApart(own, read, serials, locals);
        for (std::size_t i = 0; apart.empty() && i < locals.size(); i++) tree_.setResolution(locals[i].second, tree_.resolution(locals[i].first));
        p_.tmpl_.builtCensus_[apart.empty() ? "substituted" : "replayed: " + apart]++;
        if (apart.empty()) lowered_ = symbol;
        return apart.empty() ? read : own;
    }
    return typeFunction(fn);
}

TypeId Typer::typeUnder(syntax::NodeId e, const std::string &binding) {
    return TypeTable::id(tree_.node(typedUnder(e, binding)).type);
}

TypedId Typer::typedUnder(syntax::NodeId e, const std::string &binding) {
    binding_ = binding;
    const TypedId t = typeExpression(e);
    binding_.clear();
    return t;
}

TypeId Typer::boundValue(TypeId t) const {
    return binding_.empty() ? t : TypeTable::id(p_.tmpl_.valueUnder(p_.tmpl_.bound_.at(binding_).s, p_.types_.type(t)));
}

TypeId Typer::bound(TypeId t) const {
    return binding_.empty() ? t : TypeTable::id(p_.tmpl_.substitute(p_.tmpl_.bound_.at(binding_).s, p_.types_.type(t), Templates::Keyed).type);
}

// m8r5k47: a `var` or name of an `auto` local the binding leaves dependent, typed as its initialiser `*p` is under the binding
// (Templates::autoVarType, which substShape asked); else null.
const Type *Typer::autoType(const Parser &p, const std::string &binding, syntax::NodeId id) {
    if (binding.empty() || p.tmpl_.bound_.count(binding) == 0) return nullptr;
    Templates &t = const_cast<Templates &>(p.tmpl_);     // the binding's ids, made at need, are the Typer's to make too
    const Templates::Substituted &s = p.tmpl_.bound_.at(binding).s;
    return p.syntaxTree_.node(id).kind == syntax::Kind::Var ? t.autoVarType(id, s, false) : t.autoLocalType(id, s, false);
}

// Every fact of a typed node the lowering reads, but its syntax and declaration ids: the two bodies' own nodes.
// Two string labels of one string: the same label, or a made body's and its replay's over the same bytes in the program.
bool Typer::sameString(const std::string &a, const std::string &b) const {
    if (a == b) return true;
    if (a.empty() || b.empty() || p_.current_ == nullptr) return false;
    const std::vector<StringLit> &all = p_.current_->module.data.strings;
    std::size_t x = all.size(), y = all.size();
    for (std::size_t k = 0; k < all.size(); k++) {
        if (all[k].label == a) x = k;
        if (all[k].label == b) y = k;
    }
    return x != all.size() && y != all.size() && all[x].bytes == all[y].bytes && all[x].width == all[y].width;
}

std::string Typer::typedApart(TypedId a, TypedId b, std::map<int, int> &serials, std::vector<std::pair<TypedId, TypedId> > &locals) const {
    const TypedNode &x = tree_.node(a), &y = tree_.node(b);
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Kind k = st.node(x.syntax).kind;
    const std::string at = std::string("a '") + syntax::kindName(k) + "' ";
    // A `var` is spelled with its type, `$T0 a` against `int a` (an unnamed one is its type alone), and a function with its
    // arguments: what follows a var's type, its name, is held, and a function's spelling not at all.
    const std::string &u = st.text(x.syntax), &w = st.text(y.syntax);
    const auto ut = p_.declaredTypes_.find(x.syntax.v), wt = p_.declaredTypes_.find(y.syntax.v);
    const bool named = k == syntax::Kind::Var && ut != p_.declaredTypes_.end() && wt != p_.declaredTypes_.end() &&
                       u.compare(0, ut->second->describe().size(), ut->second->describe()) == 0 &&
                       w.compare(0, wt->second->describe().size(), wt->second->describe()) == 0 &&
                       u.substr(ut->second->describe().size()) == w.substr(wt->second->describe().size());
    // `(T)e` and `T(e)` are spelled as the type they record, which the cast's type holds below (Templates::valueCast).
    const auto uc = p_.castTypes_.find(x.syntax.v), wc = p_.castTypes_.find(y.syntax.v);
    const bool cast = k == syntax::Kind::Cast && uc != p_.castTypes_.end() && wc != p_.castTypes_.end() &&
                      u == uc->second->describe() && w == wc->second->describe();
    // A base's entry is spelled `B<T>` in the read and `B<int>` in the replay: its template's name is what both name (m8r5k31).
    const bool base = k == syntax::Kind::MemInit && u.find('<') != std::string::npos && u.substr(0, u.find('<')) == w.substr(0, w.find('<'));
    const bool spelled = k == syntax::Kind::Function || named || cast || base;
    if (k != st.node(y.syntax).kind || (!spelled && u != w)) return at + "read apart from its replay: its spelling";
    if (st.node(x.syntax).loc != st.node(y.syntax).loc) return at + "read apart from its replay: its place";
    if (x.count != y.count) return at + "read apart from its replay: its parts";
    if (x.type != y.type && k == syntax::Kind::Var)    // the read's type named: what the binding did not carry
        return at + "typed apart from its replay: " + (y.type != nullptr ? y.type->describe() : std::string("untyped"));
    if (x.type != y.type || x.castType != y.castType) return at + "typed apart from its replay";
    if (x.category != y.category && x.category != ValueCategory::Unknown && y.category != ValueCategory::Unknown)
        return at + "typed apart from its replay: its value category";
    if (x.folded.has != y.folded.has || x.folded.value != y.folded.value || x.folded.type != y.folded.type ||
        (x.literal == 0) != (y.literal == 0) || tree_.literal(a).text != tree_.literal(b).text ||
        !sameString(tree_.stringLabel(a), tree_.stringLabel(b)) || x.initForm != y.initForm || x.forParts != y.forParts ||
        x.bounds != y.bounds || x.decl.valid() != y.decl.valid())
        return at + "folded or formed apart from its replay";
    const Resolution &r = tree_.resolution(a), &q = tree_.resolution(b);
    if (r.what != q.what) return at + "resolved apart from its replay: its kind";
    if (r.what == Resolution::Local && r.serial != q.serial) {
        // The read numbers its locals as a function of its own; each is the replay's local declared in its place.
        if (k == syntax::Kind::Var && serials.count(q.serial) == 0) serials[q.serial] = r.serial;
        if (serials.count(q.serial) == 0 || serials[q.serial] != r.serial) return at + "resolved apart from its replay: its serial";
        locals.push_back(std::make_pair(a, b));
    } else if (r.serial != q.serial) return at + "resolved apart from its replay: its serial";
    if (r.type != q.type) return at + "resolved apart from its replay: its type";
    if (r.owner != q.owner || r.symbol != q.symbol ||
        r.value != q.value || r.isConst != q.isConst || r.isThreadLocal != q.isThreadLocal || r.isVolatile != q.isVolatile ||
        r.viaWrapper != q.viaWrapper || r.hasThis != q.hasThis || r.indirect != q.indirect || r.vslot != q.vslot || r.name != q.name)
        return at + "resolved apart from its replay";
    for (std::uint32_t i = 0; i < x.count; i++) {
        const std::string apart = typedApart(tree_.child(a, i), tree_.child(b, i), serials, locals);
        if (!apart.empty()) return apart;
    }
    return std::string();
}

TypeId Typer::declaredReturnOf(syntax::NodeId fn, const std::string &symbol) const {
    const TypeId declared = declaredReturn(fn);
    const std::map<std::string, Templates::Bound>::const_iterator b = p_.tmpl_.bound_.find(symbol);
    if (!declared.valid() || b == p_.tmpl_.bound_.end() || fn.v != b->second.read.v) return declared;
    const TypeId t = TypeTable::id(p_.tmpl_.substitute(b->second.s, p_.types_.type(declared), Templates::Keyed).type);
    const Type &read = p_.types_.type(declared)->isReference() ? *p_.types_.type(declared)->referent() : *p_.types_.type(declared);
    const bool open = read.dependentExpr() != nullptr || !t.valid() || p_.dependentType(p_.types_.type(t));
    const TypeId instance = open ? TypeTable::id(p_.tmpl_.instanceReturns(symbol)) : TypeId();
    return instance.valid() ? instance : t;     // cx-m86h: as Templates::madeFromRead's
}

Census Typer::census(const Parser &p, const Program &program) {
    Census c;
    std::map<std::string, std::size_t> bySymbol;
    std::map<std::string, int> kinds;
    for (std::size_t i = 0; i < program.functions.size(); i++) {
        bySymbol[program.functions[i].symbol()] = i;
        if (!program.functions[i].synthesised().empty()) kinds[program.functions[i].synthesised()]++;
    }
    c.emitted = static_cast<int>(program.functions.size());
    // Every live `function` node that defined a symbol: a root, or a lambda's call operator under its `lambda` node.
    const syntax::Tree &st = p.syntaxTree_;
    for (std::uint32_t i = 1; i <= st.size(); i++) {
        const syntax::NodeId id(i);
        if (st.node(id).kind != syntax::Kind::Function || st.node(id).dead) continue;
        std::unordered_map<std::uint32_t, std::string>::const_iterator sym = p.syntaxFunctions_.find(i);
        if (sym == p.syntaxFunctions_.end()) continue;      // a declaration with no body
        std::map<std::string, std::size_t>::const_iterator at = bySymbol.find(sym->second);
        if (at == bySymbol.end()) continue;                 // read and then pruned: an unused inline
        if (std::getenv("CXX1_CENSUS") != nullptr) std::fprintf(stderr, "body %s\n", sym->second.c_str());
        c.bodies.push_back(std::make_pair(id, at->second));
    }
    // M8.2: a specialization made with no replay has its read for its root, placed where its own function stands.
    for (std::set<std::string>::const_iterator k = p.tmpl_.unreplayed_.begin(); k != p.tmpl_.unreplayed_.end(); ++k) {
        const std::map<std::string, std::size_t>::const_iterator at = bySymbol.find(*k);
        if (at == bySymbol.end()) continue;
        std::size_t to = 0;
        while (to < c.bodies.size() && c.bodies[to].second < at->second) to++;
        c.bodies.insert(c.bodies.begin() + static_cast<long>(to), std::make_pair(p.tmpl_.bound_.at(*k).read, at->second));
    }
    for (std::map<std::string, int>::const_iterator k = kinds.begin(); k != kinds.end(); ++k) c.synthesised.push_back(*k);
    return c;
}

std::string Typer::censusLine(const Census &c) {
    int synth = 0;
    for (std::size_t i = 0; i < c.synthesised.size(); i++) synth += c.synthesised[i].second;
    char line[120];
    std::snprintf(line, sizeof line, "functions=%d bodies=%zu synthesised=%d", c.emitted, c.bodies.size(), synth);
    return line;
}

std::string Typer::censusKinds(const Census &c) {
    std::string kinds;
    for (std::size_t i = 0; i < c.synthesised.size(); i++)
        kinds += (i == 0 ? "  compiler-written: " : ", ") + c.synthesised[i].first + "=" + std::to_string(c.synthesised[i].second);
    return kinds.empty() ? kinds : kinds + "\n";
}

std::string Typer::check(Parser &p, const Program &program, const Source &src, int *differ) {
    Typer typer(p);
    const syntax::Tree &st = p.syntaxTree_;
    const Census c = census(p, program);
    typer.recorded_ = 0;
    std::map<std::string, int> untyped;
    int nodes = 0;
    std::vector<std::string> under(1);      // by typed id: the binding its body was typed under, empty for none
    for (std::size_t i = 0; i < c.bodies.size(); i++) {
        const std::size_t before = typer.tree().size();
        // M8.2: a body made with no replay is its read, typed under its binding as the lowering types it (typeBody).
        const std::string &symbol = program.functions[c.bodies[i].second].symbol();
        const std::map<std::string, Templates::Bound>::const_iterator b = p.tmpl_.bound_.find(symbol);
        if (p.tmpl_.unreplayed_.count(symbol) && b != p.tmpl_.bound_.end() && c.bodies[i].first.v == b->second.read.v) typer.binding_ = symbol;
        typer.typeFunction(c.bodies[i].first);
        under.resize(typer.tree().size() + 1, typer.binding_);
        typer.binding_.clear();
        nodes += static_cast<int>(typer.tree().size() - before);
    }
    std::string out;
    int typed = 0, entity = 0, copy = 0;
    for (std::uint32_t i = 1; i <= typer.tree().size(); i++) {
        const TypedNode &n = typer.tree().node(TypedId(i));
        const syntax::Kind kind = st.node(n.syntax).kind;
        const std::string differs = recordDiffers(p, typer.tree(), TypedId(i), i < under.size() ? under[i] : std::string());
        if (!differs.empty()) {
            copy++;
            out += src.where(st.node(n.syntax).loc) + ": " + syntax::kindName(kind) + " '" + st.text(n.syntax) +
                   "': " + differs + " on the typed tree is not the parser's\n";
        }
        if (n.type == nullptr) {
            if (kind < syntax::Kind::Block) untyped[syntax::kindName(kind)]++;      // an expression typed null
            if (kind < syntax::Kind::Block && std::getenv("CXX1_UNTYPED") != nullptr)
                std::fprintf(stderr, "untyped %s: %s '%s'\n", src.where(st.node(n.syntax).loc).c_str(), syntax::kindName(kind),
                             st.text(n.syntax).c_str());
            continue;
        }
        typed++;
        std::unordered_map<std::uint32_t, char>::const_iterator from = typer.source_.find(n.syntax.v);
        if (from != typer.source_.end() && from->second == 'e') entity++;
    }
    // The census holds when every emitted function is a body or compiler-written; a copy differing fails it too (M3b.7).
    int synth = 0;
    for (std::size_t i = 0; i < c.synthesised.size(); i++) synth += c.synthesised[i].second;
    const int outside = c.emitted - static_cast<int>(c.bodies.size()) - synth;
    if (outside != 0) out += "-check=typed: " + std::to_string(outside) + " emitted functions are neither a body nor compiler-written\n";
    *differ = copy + (outside != 0 ? 1 : 0);
    int unt = 0;
    std::string kinds;
    for (std::map<std::string, int>::const_iterator k = untyped.begin(); k != untyped.end(); ++k) {
        unt += k->second;
        kinds += (kinds.empty() ? "  untyped: " : ", ") + k->first + "=" + std::to_string(k->second);
    }
    char line[240];
    std::snprintf(line, sizeof line, "-check=typed: %s nodes=%d typed=%d untyped=%d copy=%d recorded=%d entity=%d\n",
                  censusLine(c).c_str(), nodes, typed, unt, copy, typer.recorded_, entity);
    return out + line + censusKinds(c) + (kinds.empty() ? std::string() : kinds + "\n");
}


// One body's nodes numbered from 1 within it, so a change in one function moves no other's lines.
std::string Typer::dump(Parser &p, const Program &program) {
    static const char *const whats[] = { "none", "local", "global", "function", "call", "callee", "member", "enumerator",
                                         "static-member", "this", "temporary", "type-name", "value" };
    static_assert(sizeof(whats) / sizeof(whats[0]) == Resolution::Value + 1, "one name for each Resolution::What");
    Typer typer(p);
    const syntax::Tree &st = p.syntaxTree_;
    const Census c = census(p, program);
    std::string out;
    for (std::size_t b = 0; b < c.bodies.size(); b++) {
        const std::uint32_t base = static_cast<std::uint32_t>(typer.tree().size());
        typer.typeFunction(c.bodies[b].first);
        out += "function " + program.functions[c.bodies[b].second].symbol() + "\n";
        for (std::uint32_t i = base + 1; i <= typer.tree().size(); i++) {
            const TypedNode &n = typer.tree().node(TypedId(i));
            out += "  " + std::to_string(i - base) + " " + syntax::kindName(st.node(n.syntax).kind) + " [";
            for (std::uint32_t k = 0; k < n.count; k++) {
                const std::uint32_t part = typer.tree().child(TypedId(i), k).v;
                out += (k == 0 ? "" : " ") + (part > base ? std::to_string(part - base) : std::string("-"));
            }
            std::string text = st.text(n.syntax);
            if (text.size() > 32) text = text.substr(0, 29) + "...";
            for (std::size_t k = 0; k < text.size(); k++)
                if (text[k] == '\n' || text[k] == '\r' || text[k] == '\t') text[k] = ' ';
            out += "] '" + text + "' : " + (n.type != nullptr ? n.type->describe() : std::string("null"));
            if (n.resolved != 0) {
                const Resolution &r = typer.tree().resolution(TypedId(i));
                out += std::string(" rec=") + whats[r.what];
                if (!r.symbol.empty()) out += " " + r.symbol;
                if (r.type.valid()) out += " (" + p.types_.type(r.type)->describe() + ")";
            }
            if (n.castType.valid()) out += " cast=" + p.types_.type(n.castType)->describe();
            if (n.folded.has) out += " fold=" + std::to_string(n.folded.value);
            // CPP11_DUMP_CATEGORY: the node's value category beside it, for a probe held against clang's decltype((e))
            static const std::string cats[] = { "", " cat=lvalue", " cat=xvalue", " cat=prvalue" };
            if (std::getenv("CPP11_DUMP_CATEGORY")) out += cats[static_cast<int>(n.category)];
            out += "\n";
        }
    }
    return out;
}
}   // namespace sema
