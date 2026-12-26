#include <Z/Zaban/AST/Atomics/Literal.hpp>
#include <Z/Zaban/AST/Expressions/GroupExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrimaryExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Condition.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/IfExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/LoopExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/HeaderConditions.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    namespace ZExpressions = AST::ZLang::Expressions;

    using ConditionCombinator =
        AST::ZLang::ConditionCombinatorNode<ZOffsetType>;
    using CombinatorOperator = AST::ZLang::ConditionCombinatorOperator;
    using ExpressionCondition =
        AST::ZLang::ExpressionConditionNode<ZOffsetType>;

    static std::optional<AST::BooleanOperator> comparison_operator(
        ZTokenKind kind) {
        switch (kind) {
            case ZTokenKind::EqualEqual:
                return AST::BooleanOperator::Eq;
            case ZTokenKind::ExclamEqual:
                return AST::BooleanOperator::Neq;
            case ZTokenKind::Lesser:
                return AST::BooleanOperator::Lt;
            case ZTokenKind::LesserEqual:
                return AST::BooleanOperator::Lte;
            case ZTokenKind::Greater:
                return AST::BooleanOperator::Gt;
            case ZTokenKind::GreaterEqual:
                return AST::BooleanOperator::Gte;
            default:
                return std::nullopt;
        }
    }

    ZExpression ZParser::parse_conditional() {
        const auto begin   = this->here().begin;
        const bool is_loop = this->at(ZTokenKind::Loop);
        this->take();  // consume 'if' or 'loop'

        const auto close = is_loop ? ZTokenKind::EndLoop : ZTokenKind::EndIf;
        const std::string_view close_reason =
            is_loop ? "Expected 'endloop'." : "Expected 'endif'.";

        const auto finish = [&](auto&&... parts) -> ZExpression {
            if (is_loop) {
                return this
                    ->make<ZExpressions::LoopExpressionNode<ZOffsetType>>(
                        begin, std::forward<decltype(parts)>(parts)...);
            }
            return this->make<ZExpressions::IfExpressionNode<ZOffsetType>>(
                begin, std::forward<decltype(parts)>(parts)...);
        };

        if (this->at(ZTokenKind::Else) || this->at(close)) {
            return this->fail(ZParserDiagnosticKind::ErrorMissingWhen,
                              "Expected a condition or a 'when' clause.");
        }

        AST::ZLang::HeaderConditions<ZOffsetType> headers;

        if (!this->at(ZTokenKind::When)) {
            const auto headers_begin = this->here().begin;
            auto       first         = this->parse_expression();
            if (first == nullptr) return nullptr;

            if (this->at(ZTokenKind::Is) || this->at(ZTokenKind::EqualBig)) {
                ZPattern pattern;
                if (this->accept(ZTokenKind::Is)) {
                    pattern = this->parse_pattern();
                    if (pattern == nullptr) return nullptr;
                }
                if (!this->expect(ZTokenKind::EqualBig,
                                  "Expected '=>' after the condition.")) {
                    return nullptr;
                }
                auto body = this->parse_statement();
                if (body == nullptr) return nullptr;
                auto otherwise = this->parse_optional_else();
                if (!otherwise || !this->expect(close, close_reason)) {
                    return nullptr;
                }
                return finish(
                    ZExpressions::ShortForm<ZOffsetType>{
                        std::move(first), std::move(pattern), std::move(body)},
                    std::move(*otherwise));
            }

            std::vector<ZExpression> list{std::move(first)};
            while (this->accept(ZTokenKind::Comma)) {
                auto header = this->parse_expression();
                if (header == nullptr) return nullptr;
                list.push_back(std::move(header));
            }
            headers = this->make<AST::ZLang::HeaderConditionsNode<ZOffsetType>>(
                headers_begin, std::move(list));

            if (!this->at(ZTokenKind::When)) {
                return this->fail(ZParserDiagnosticKind::ErrorMissingWhen,
                                  "Expected '=>', ',' or 'when' after the "
                                  "condition.");
            }
        }

        std::vector<AST::ZLang::WhenClause<ZOffsetType>> whens;
        while (this->at(ZTokenKind::When)) {
            auto when = this->parse_when_clause();
            if (when == nullptr) return nullptr;
            whens.push_back(std::move(when));
        }

        auto otherwise = this->parse_optional_else();
        if (!otherwise || !this->expect(close, close_reason)) return nullptr;
        return finish(std::move(headers), std::move(whens),
                      std::move(*otherwise));
    }

    /// nullopt is a failure. A missing clause is a nullptr.
    std::optional<AST::ZLang::ElseClause<ZOffsetType>>
    ZParser::parse_optional_else() {
        const auto begin = this->here().begin;
        if (!this->accept(ZTokenKind::Else)) {
            return AST::ZLang::ElseClause<ZOffsetType>{};
        }

        if (!this->expect(ZTokenKind::EqualBig,
                          "Expected '=>' after 'else'.")) {
            return std::nullopt;
        }
        auto body = this->parse_statement();
        if (body == nullptr) return std::nullopt;
        return this->make<AST::ZLang::ElseNode<ZOffsetType>>(begin,
                                                             std::move(body));
    }

    AST::ZLang::WhenClause<ZOffsetType> ZParser::parse_when_clause() {
        const auto begin = this->here().begin;
        this->take();  // consume 'when'
        const bool is_independent = this->accept(ZTokenKind::All);

        auto condition = this->parse_condition();
        if (condition == nullptr ||
            !this->expect(ZTokenKind::EqualBig,
                          "Expected '=>' after the condition.")) {
            return nullptr;
        }
        auto body = this->parse_statement();
        if (body == nullptr) return nullptr;

        return this->make<AST::ZLang::WhenNode<ZOffsetType>>(
            begin, is_independent, std::move(condition), std::move(body));
    }

    ZCondition ZParser::parse_condition(bool after_paren) {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        const auto begin = this->here().begin;
        auto       left  = this->parse_and_condition(after_paren);

        while (left != nullptr && this->accept(ZTokenKind::Or)) {
            auto right = this->parse_and_condition(false);
            if (right == nullptr) return nullptr;
            left = this->make<ConditionCombinator>(begin, std::move(left),
                                                   CombinatorOperator::Or,
                                                   std::move(right));
        }
        return left;
    }

    ZCondition ZParser::parse_and_condition(bool after_paren) {
        const auto begin = this->here().begin;
        auto       left  = this->parse_primary_condition(after_paren);

        while (left != nullptr && this->accept(ZTokenKind::And)) {
            auto right = this->parse_primary_condition(false);
            if (right == nullptr) return nullptr;
            left = this->make<ConditionCombinator>(begin, std::move(left),
                                                   CombinatorOperator::And,
                                                   std::move(right));
        }
        return left;
    }

    ZCondition ZParser::parse_primary_condition(bool after_paren) {
        const auto begin = this->here().begin;

        if (comparison_operator(this->kind())) {
            auto comparison = this->parse_condition_comparison();
            if (!comparison) return nullptr;
            return this->make<AST::ZLang::HalfCondition<ZOffsetType>>(
                begin, std::move(*comparison));
        }

        switch (this->kind()) {
            case ZTokenKind::LParen:
                return this->parse_grouped_condition();
            case ZTokenKind::LBrak:
                return this->parse_function_condition(after_paren);
            case ZTokenKind::Is: {
                this->take();
                auto pattern = this->parse_pattern();
                if (pattern == nullptr) return nullptr;
                return this
                    ->make<AST::ZLang::PatternConditionNode<ZOffsetType>>(
                        begin, nullptr, std::move(pattern));
            }
            default:
                return this->parse_expression_condition();
        }
    }

    /// `expression [ "is" pattern ]`
    ZCondition ZParser::parse_expression_condition(ZExpression seed) {
        auto expression = this->parse_expression(std::move(seed));
        if (expression == nullptr) return nullptr;
        const auto begin = expression->location().begin;

        if (!this->accept(ZTokenKind::Is)) {
            return this->make<ExpressionCondition>(begin,
                                                   std::move(expression));
        }

        auto pattern = this->parse_pattern();
        if (pattern == nullptr) return nullptr;
        return this->make<AST::ZLang::PatternConditionNode<ZOffsetType>>(
            begin, std::move(expression), std::move(pattern));
    }

    /// The expression that a condition consists of, or nullptr when it uses
    /// condition syntax. `((a + 1))` is still an expression.
    static ZExpression plain_expression(const ZCondition& condition) {
        if (auto plain =
                std::dynamic_pointer_cast<ExpressionCondition>(condition)) {
            return plain->get_expression();
        }

        auto group = std::dynamic_pointer_cast<
            AST::ZLang::GroupConditionNode<ZOffsetType>>(condition);
        if (group == nullptr) return nullptr;

        auto inner = plain_expression(group->get_inner());
        if (inner == nullptr) return nullptr;

        auto expression =
            std::make_shared<AST::Expressions::GroupExpression<ZOffsetType>>(
                std::move(inner));
        expression->set_location(group->location());
        return expression;
    }

    /// `( ... )` is a condition, but `(a + 1) == 2` is an expression that
    /// starts with a group (D-b). Which one it is shows only after the `)`, so
    /// a group that held a plain expression becomes the first operand of a
    /// longer one instead of being parsed a second time.
    ZCondition ZParser::parse_grouped_condition() {
        const auto begin = this->here().begin;
        this->take();  // consume '('

        auto inner = this->parse_condition(true);
        if (inner == nullptr ||
            !this->expect(ZTokenKind::RParen,
                          "Expected ')' after the condition.")) {
            return nullptr;
        }

        switch (this->kind()) {
            // What can follow a complete condition.
            case ZTokenKind::EqualBig:
            case ZTokenKind::And:
            case ZTokenKind::Or:
            case ZTokenKind::RParen:
                break;
            default:
                if (auto plain = plain_expression(inner)) {
                    return this->parse_expression_condition(
                        this->make<
                            AST::Expressions::GroupExpression<ZOffsetType>>(
                            begin, std::move(plain)));
                }
                break;
        }

        return this->make<AST::ZLang::GroupConditionNode<ZOffsetType>>(
            begin, std::move(inner));
    }

    /// `[a, b] f [ == value ]`
    ZCondition ZParser::parse_function_condition(bool after_paren) {
        const auto begin = this->here().begin;

        bool trailing_comma = false;
        auto list           = this->parse_array_literal(&trailing_comma);
        if (list == nullptr) return nullptr;

        if (!this->at(ZTokenKind::Identifier)) {
            if (after_paren) {
                // `([1, 2] == x)`
                return this->parse_expression_condition(
                    this->make<
                        AST::Expressions::PrimaryExpression<ZOffsetType>>(
                        begin, std::move(list)));
            }
            return this->fail(ZParserDiagnosticKind::ErrorArrayInCondition,
                              "Expected a function name after ']'. Put an "
                              "array literal in parentheses here.");
        }
        if (trailing_comma) {
            return this->fail(ZParserDiagnosticKind::ErrorExpectedExpression,
                              "The arguments of a function condition cannot "
                              "end with a comma.");
        }
        auto callee = this->parse_identifier_atomic("Expected a function.");

        std::optional<AST::ZLang::ConditionComparison<ZOffsetType>> comparison;
        if (comparison_operator(this->kind())) {
            comparison = this->parse_condition_comparison();
            if (!comparison) return nullptr;
        }

        auto arguments = list->cast<AST::Atomics::Literal<ZOffsetType>>()
                             ->get<std::vector<ZExpression>>();
        if (arguments.empty()) {
            return this->make<AST::ZLang::PassAllConditionNode<ZOffsetType>>(
                begin, std::move(callee), std::move(comparison));
        }
        return this->make<AST::ZLang::ExactConditionNode<ZOffsetType>>(
            begin, std::move(callee), std::move(arguments),
            std::move(comparison));
    }

    /// `comparison_op bit_or`, at a comparison operator.
    std::optional<AST::ZLang::ConditionComparison<ZOffsetType>>
    ZParser::parse_condition_comparison() {
        const auto op = comparison_operator(this->kind());
        this->take();

        auto operand = this->parse_comparison_operand();
        if (operand == nullptr) return std::nullopt;

        if (comparison_operator(this->kind())) {
            this->fail(ZParserDiagnosticKind::ErrorChainedComparison,
                       "Comparisons do not chain. Combine conditions with "
                       "'and'.");
            return std::nullopt;
        }
        return AST::ZLang::ConditionComparison<ZOffsetType>{*op,
                                                            std::move(operand)};
    }
}  // namespace Z::Zaban::Langs::ZLang
