#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace axiovar {

struct SemType;
using SemTypePtr = std::shared_ptr<SemType>;

struct SemType {
    enum class Kind {
        Error,
        Void,
        Bool,
        Char,
        Str,
        Int,
        Float,
        Ptr,
        Ref,
        Array,
        Named,
        GenericParam,
        Null
    };

    Kind kind = Kind::Error;
    uint16_t bit_width = 0;     // Para Int y Float
    bool is_signed = false;     // Para Int
    bool is_platform_size = false; // Para usize / isize
    bool is_mut_ref = false;    // Para Ref
    std::string name;           // Para Named / GenericParam
    SemTypePtr inner;           // Para Ptr / Ref / Array element
    int64_t array_len = -1;     // >= 0 para T[N], -1 para []
    std::vector<SemTypePtr> type_args;

    bool is_integer() const { return kind == Kind::Int; }
    bool is_float() const { return kind == Kind::Float; }
    bool is_numeric() const { return kind == Kind::Int || kind == Kind::Float; }

    std::string to_string() const {
        switch (kind) {
            case Kind::Error: return "<error>";
            case Kind::Void: return "void";
            case Kind::Bool: return "bool";
            case Kind::Char: return "char";
            case Kind::Str: return "str";
            case Kind::Null: return "null";
            case Kind::Int:
                if (is_platform_size) return is_signed ? "isize" : "usize";
                return (is_signed ? "i" : "u") + std::to_string(bit_width);
            case Kind::Float:
                return "f" + std::to_string(bit_width);
            case Kind::Ptr:
                return "ptr<" + (inner ? inner->to_string() : "?") + ">";
            case Kind::Ref:
                return std::string("&") + (is_mut_ref ? "mut " : "") + (inner ? inner->to_string() : "?");
            case Kind::Array:
                return (inner ? inner->to_string() : "?") + "[" + (array_len >= 0 ? std::to_string(array_len) : "") + "]";
            case Kind::GenericParam:
                return name;
            case Kind::Named: {
                std::string s = name;
                if (!type_args.empty()) {
                    s += "<";
                    for (size_t i = 0; i < type_args.size(); ++i) {
                        if (i > 0) s += ", ";
                        s += type_args[i]->to_string();
                    }
                    s += ">";
                }
                return s;
            }
        }
        return "?";
    }

    static SemTypePtr make_primitive(Kind k) {
        auto t = std::make_shared<SemType>();
        t->kind = k;
        return t;
    }

    static SemTypePtr make_int(uint16_t bits, bool is_signed, bool platform = false) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Int;
        t->bit_width = bits;
        t->is_signed = is_signed;
        t->is_platform_size = platform;
        return t;
    }

    static SemTypePtr make_float(uint16_t bits) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Float;
        t->bit_width = bits;
        return t;
    }

    static SemTypePtr make_ptr(SemTypePtr inner) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Ptr;
        t->inner = std::move(inner);
        return t;
    }

    static SemTypePtr make_ref(bool is_mut, SemTypePtr inner) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Ref;
        t->is_mut_ref = is_mut;
        t->inner = std::move(inner);
        return t;
    }

    static SemTypePtr make_array(SemTypePtr elem, int64_t len) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Array;
        t->inner = std::move(elem);
        t->array_len = len;
        return t;
    }

    static SemTypePtr make_named(std::string name, std::vector<SemTypePtr> args = {}) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::Named;
        t->name = std::move(name);
        t->type_args = std::move(args);
        return t;
    }

    static SemTypePtr make_generic(std::string name) {
        auto t = std::make_shared<SemType>();
        t->kind = Kind::GenericParam;
        t->name = std::move(name);
        return t;
    }
};

inline bool same_type(const SemTypePtr& a, const SemTypePtr& b) {
    if (!a || !b) return false;
    if (a->kind != b->kind) return false;
    switch (a->kind) {
        case SemType::Kind::Error:
        case SemType::Kind::Void:
        case SemType::Kind::Bool:
        case SemType::Kind::Char:
        case SemType::Kind::Str:
        case SemType::Kind::Null:
            return true;
        case SemType::Kind::Int:
            return a->bit_width == b->bit_width && a->is_signed == b->is_signed &&
                   a->is_platform_size == b->is_platform_size;
        case SemType::Kind::Float:
            return a->bit_width == b->bit_width;
        case SemType::Kind::Ptr:
            return same_type(a->inner, b->inner);
        case SemType::Kind::Ref:
            return a->is_mut_ref == b->is_mut_ref && same_type(a->inner, b->inner);
        case SemType::Kind::Array:
            return a->array_len == b->array_len && same_type(a->inner, b->inner);
        case SemType::Kind::GenericParam:
            return a->name == b->name;
        case SemType::Kind::Named:
            if (a->name != b->name || a->type_args.size() != b->type_args.size()) return false;
            for (size_t i = 0; i < a->type_args.size(); ++i) {
                if (!same_type(a->type_args[i], b->type_args[i])) return false;
            }
            return true;
    }
    return false;
}

} // namespace axiovar
