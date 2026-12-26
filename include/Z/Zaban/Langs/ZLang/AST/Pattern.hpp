#pragma once

#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Node.hpp>
#include <memory>
#include <vector>

namespace Z::Zaban::AST::ZLang {
    enum class PatternKind {
        /// A literal, optionally negated.
        Literal,
        /// A name or path, optionally with arguments. Name resolution decides
        /// whether it is a constructor, a wildcard or a new binding.
        Name,
    };

    /** @brief Base node for the patterns that follow `is`. */
    template<typename OffsetType = std::size_t>
    class PatternNode : public ZLang::Node<OffsetType> {
       public:
        virtual PatternKind get_pattern_kind() const = 0;

        NodeKind z_node_kind() const override {
            return NodeKind::Pattern;
        }
    };

    template<typename OffsetType = std::size_t>
    using Pattern = std::shared_ptr<PatternNode<OffsetType>>;

    template<typename OffsetType = std::size_t>
    class LiteralPatternNode : public PatternNode<OffsetType> {
       private:
        Atomic<OffsetType> m_literal;
        bool               m_is_negative;

       public:
        LiteralPatternNode(Atomic<OffsetType> literal, bool is_negative) :
            m_literal(std::move(literal)), m_is_negative(is_negative) {
        }

        PatternKind get_pattern_kind() const override {
            return PatternKind::Literal;
        }

        Atomic<OffsetType> get_literal() const {
            return this->m_literal;
        }

        /** @brief Returns whether a `-` precedes the literal. */
        bool is_negative() const {
            return this->m_is_negative;
        }
    };

    /** @brief One field of a brace pattern: `a`, or `a: pattern`. */
    template<typename OffsetType = std::size_t>
    struct FieldPattern {
        Atomic<OffsetType> name;
        /// nullptr for the short form, which binds the field to its own name.
        Pattern<OffsetType> pattern;
    };

    enum class PatternArgumentsKind {
        /// `None`
        None,
        /// `Some(x)`
        Positional,
        /// `Color::Red { a, b: x }`
        Fields,
    };

    template<typename OffsetType = std::size_t>
    class NamePatternNode : public PatternNode<OffsetType> {
       private:
        std::vector<Atomic<OffsetType>>       m_path;
        PatternArgumentsKind                  m_arguments_kind;
        std::vector<Pattern<OffsetType>>      m_positional;
        std::vector<FieldPattern<OffsetType>> m_fields;

       public:
        explicit NamePatternNode(std::vector<Atomic<OffsetType>> path) :
            m_path(std::move(path)),
            m_arguments_kind(PatternArgumentsKind::None) {
        }

        NamePatternNode(std::vector<Atomic<OffsetType>>  path,
                        std::vector<Pattern<OffsetType>> positional) :
            m_path(std::move(path)),
            m_arguments_kind(PatternArgumentsKind::Positional),
            m_positional(std::move(positional)) {
        }

        NamePatternNode(std::vector<Atomic<OffsetType>>       path,
                        std::vector<FieldPattern<OffsetType>> fields) :
            m_path(std::move(path)),
            m_arguments_kind(PatternArgumentsKind::Fields),
            m_fields(std::move(fields)) {
        }

        PatternKind get_pattern_kind() const override {
            return PatternKind::Name;
        }

        /** @brief Returns the `::`-separated segments. Never empty. */
        const std::vector<Atomic<OffsetType>>& get_path() const {
            return this->m_path;
        }

        PatternArgumentsKind get_arguments_kind() const {
            return this->m_arguments_kind;
        }

        const std::vector<Pattern<OffsetType>>& get_positional() const {
            return this->m_positional;
        }

        const std::vector<FieldPattern<OffsetType>>& get_fields() const {
            return this->m_fields;
        }
    };
}  // namespace Z::Zaban::AST::ZLang
