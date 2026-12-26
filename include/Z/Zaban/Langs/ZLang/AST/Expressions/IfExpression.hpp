#pragma once

#include <Z/Zaban/Langs/ZLang/AST/Expressions/ConditionalExpression.hpp>
#include <vector>

namespace Z::Zaban::AST::ZLang::Expressions {
    /** @brief Represents `if ... endif`. */
    template<typename OffsetType = std::size_t>
    class IfExpressionNode : public ConditionalExpressionNode<OffsetType> {
       public:
        IfExpressionNode(ShortForm<OffsetType>  short_form,
                         ElseClause<OffsetType> else_clause) :
            ConditionalExpressionNode<OffsetType>(std::move(short_form),
                                                  std::move(else_clause)) {
        }

        IfExpressionNode(HeaderConditions<OffsetType>        headers,
                         std::vector<WhenClause<OffsetType>> whens,
                         ElseClause<OffsetType>              else_clause) :
            ConditionalExpressionNode<OffsetType>(
                std::move(headers), std::move(whens), std::move(else_clause)) {
        }

        ConditionalExpressionKind condition_kind() const override {
            return ConditionalExpressionKind::If;
        }
    };
}  // namespace Z::Zaban::AST::ZLang::Expressions
