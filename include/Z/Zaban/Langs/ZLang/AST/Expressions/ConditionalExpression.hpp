#pragma once

#include <Z/Zaban/AST/Statement.hpp>
#include <Z/Zaban/Langs/ZLang/AST/ElseClause.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/HeaderConditions.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Pattern.hpp>
#include <Z/Zaban/Langs/ZLang/AST/WhenClause.hpp>
#include <optional>
#include <vector>

namespace Z::Zaban::AST::ZLang::Expressions {
    enum class ConditionalExpressionKind {
        Invalid,
        If,
        Loop,
    };

    /** @brief The short form: `value [is pattern] => body`. */
    template<typename OffsetType = std::size_t>
    struct ShortForm {
        AST::Expression<OffsetType> value;
        /// nullptr when the value is a plain bool.
        Pattern<OffsetType>   pattern;
        Statement<OffsetType> body;
    };

    /** @brief The body that `if` and `loop` share.
     *
     * It is either the short form, or headers with `when` clauses. Both can
     * end with an `else`.
     */
    template<typename OffsetType = std::size_t>
    class ConditionalExpressionNode : public ExpressionNode<OffsetType> {
       private:
        std::optional<ShortForm<OffsetType>> m_short_form;
        HeaderConditions<OffsetType>         m_headers;
        std::vector<WhenClause<OffsetType>>  m_whens;
        ElseClause<OffsetType>               m_else;

       protected:
        ConditionalExpressionNode(ShortForm<OffsetType>  short_form,
                                  ElseClause<OffsetType> else_clause) :
            m_short_form(std::move(short_form)),
            m_else(std::move(else_clause)) {
        }

        ConditionalExpressionNode(HeaderConditions<OffsetType>        headers,
                                  std::vector<WhenClause<OffsetType>> whens,
                                  ElseClause<OffsetType> else_clause) :
            m_headers(std::move(headers)), m_whens(std::move(whens)),
            m_else(std::move(else_clause)) {
        }

       public:
        ExpressionKind ex_expr_kind() const override {
            return ExpressionKind::Conditional;
        }

        virtual ConditionalExpressionKind condition_kind() const = 0;

        /** @brief Returns the short form, or nullopt for the full form. */
        const std::optional<ShortForm<OffsetType>>& get_short_form() const {
            return this->m_short_form;
        }

        /** @brief Returns the headers. nullptr when none are written. */
        HeaderConditions<OffsetType> get_headers() const {
            return this->m_headers;
        }

        const std::vector<WhenClause<OffsetType>>& get_whens() const {
            return this->m_whens;
        }

        /** @brief Returns the else clause, or nullptr. */
        ElseClause<OffsetType> get_else() const {
            return this->m_else;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Expressions
