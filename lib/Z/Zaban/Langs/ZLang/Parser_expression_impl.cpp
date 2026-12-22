#include <Z/Zaban/AST/Atomics/Identifier.hpp>
#include <Z/Zaban/AST/Expressions/AssignmentExpression.hpp>
#include <Z/Zaban/AST/Expressions/BinaryExpression.hpp>
#include <Z/Zaban/AST/Expressions/CallAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/GroupExpression.hpp>
#include <Z/Zaban/AST/Expressions/IndexAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/MemberAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrefixExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrimaryExpression.hpp>
#include <Z/Zaban/AST/Expressions/SuffixExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/FunctionExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/PathExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/StructLiteralExpression.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    namespace Expressions  = AST::Expressions;
    namespace ZExpressions = AST::ZLang::Expressions;

    using AssignmentOperator = Expressions::AssignmentOperator;
    using BinaryOperator     = Expressions::BinaryOperator;
    using PrefixOperator     = Expressions::PrefixOperator;
    using SuffixOperator     = Expressions::SuffixOperator;
    using PrimaryExpression  = Expressions::PrimaryExpression<ZOffsetType>;

    /// Binary levels from loosest to tightest. `??` and assignment are looser
    /// than all of them and associate to the right, so they are not here.
    enum Precedence : int {
        LogicalOr = 1,
        LogicalAnd,
        Comparison,
        BitOr,
        BitXor,
        BitAnd,
        Shift,
        Additive,
        Multiplicative,
    };

    struct BinaryLevel {
        BinaryOperator op;
        int            precedence;
    };

    static std::optional<BinaryLevel> binary_level(ZTokenKind kind) {
        switch (kind) {
            case ZTokenKind::PipePipe:
                return BinaryLevel{BinaryOperator::Lor, LogicalOr};
            case ZTokenKind::AmpAmp:
                return BinaryLevel{BinaryOperator::Land, LogicalAnd};
            case ZTokenKind::EqualEqual:
                return BinaryLevel{BinaryOperator::Eq, Comparison};
            case ZTokenKind::ExclamEqual:
                return BinaryLevel{BinaryOperator::Neq, Comparison};
            case ZTokenKind::Lesser:
                return BinaryLevel{BinaryOperator::Lt, Comparison};
            case ZTokenKind::LesserEqual:
                return BinaryLevel{BinaryOperator::Lte, Comparison};
            case ZTokenKind::Greater:
                return BinaryLevel{BinaryOperator::Gt, Comparison};
            case ZTokenKind::GreaterEqual:
                return BinaryLevel{BinaryOperator::Gte, Comparison};
            case ZTokenKind::Pipe:
                return BinaryLevel{BinaryOperator::Or, BitOr};
            case ZTokenKind::Caret:
                return BinaryLevel{BinaryOperator::Xor, BitXor};
            case ZTokenKind::Amp:
                return BinaryLevel{BinaryOperator::And, BitAnd};
            case ZTokenKind::LesserLesser:
                return BinaryLevel{BinaryOperator::Shl, Shift};
            case ZTokenKind::GreaterGreater:
                return BinaryLevel{BinaryOperator::Shr, Shift};
            case ZTokenKind::Plus:
                return BinaryLevel{BinaryOperator::Add, Additive};
            case ZTokenKind::Minus:
                return BinaryLevel{BinaryOperator::Sub, Additive};
            case ZTokenKind::Asterisk:
                return BinaryLevel{BinaryOperator::Mul, Multiplicative};
            case ZTokenKind::Slash:
                return BinaryLevel{BinaryOperator::Div, Multiplicative};
            case ZTokenKind::Percent:
                return BinaryLevel{BinaryOperator::Mod, Multiplicative};
            default:
                return std::nullopt;
        }
    }

    static std::optional<AssignmentOperator> assignment_operator(
        ZTokenKind kind) {
        switch (kind) {
            case ZTokenKind::Equal:
                return AssignmentOperator::None;
            case ZTokenKind::PlusEqual:
                return AssignmentOperator::Add;
            case ZTokenKind::MinusEqual:
                return AssignmentOperator::Sub;
            case ZTokenKind::AsteriskEqual:
                return AssignmentOperator::Mul;
            case ZTokenKind::SlashEqual:
                return AssignmentOperator::Div;
            case ZTokenKind::PercentEqual:
                return AssignmentOperator::Mod;
            case ZTokenKind::AmpEqual:
                return AssignmentOperator::And;
            case ZTokenKind::PipeEqual:
                return AssignmentOperator::Or;
            case ZTokenKind::CaretEqual:
                return AssignmentOperator::Xor;
            case ZTokenKind::LesserLesserEqual:
                return AssignmentOperator::Shl;
            case ZTokenKind::GreaterGreaterEqual:
                return AssignmentOperator::Shr;
            default:
                return std::nullopt;
        }
    }

    ZExpression ZParser::parse_expression(ZExpression seed) {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        auto left = this->parse_coalesce(std::move(seed));
        if (left == nullptr) return nullptr;

        const auto op = assignment_operator(this->kind());
        if (!op) return left;
        this->take();

        auto right = this->parse_expression();
        if (right == nullptr) return nullptr;

        const auto begin = left->location().begin;
        return this->make<Expressions::AssignmentExpression<ZOffsetType>>(
            begin, *op, std::move(left), std::move(right));
    }

    ZExpression ZParser::parse_coalesce(ZExpression seed) {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        auto left = this->parse_binary(LogicalOr, std::move(seed));
        if (left == nullptr || !this->accept(ZTokenKind::DQmark)) return left;

        auto right = this->parse_coalesce(nullptr);
        if (right == nullptr) return nullptr;

        const auto begin = left->location().begin;
        return this->make<Expressions::BinaryExpression<ZOffsetType>>(
            begin, std::move(left), std::move(right), BinaryOperator::Coalesce);
    }

    /// Precedence climbing: takes operators that bind at least as tightly as
    /// `min_precedence`. The right operand only takes tighter ones, which makes
    /// every level left-associative.
    ZExpression ZParser::parse_binary(int min_precedence, ZExpression seed) {
        auto left = seed == nullptr ? this->parse_prefix()
                                    : this->parse_postfix(std::move(seed));

        while (left != nullptr) {
            const auto level = binary_level(this->kind());
            if (!level || level->precedence < min_precedence) break;
            this->take();

            auto right = this->parse_binary(level->precedence + 1, nullptr);
            if (right == nullptr) return nullptr;

            const auto begin = left->location().begin;
            left = this->make<Expressions::BinaryExpression<ZOffsetType>>(
                begin, std::move(left), std::move(right), level->op);

            if (level->precedence == Comparison) {
                const auto next = binary_level(this->kind());
                if (next && next->precedence == Comparison) {
                    return this->fail(
                        ZParserDiagnosticKind::ErrorChainedComparison,
                        "Comparisons do not chain. Add parentheses.");
                }
            }
        }

        return left;
    }

    /// The operand of a half-condition. It stops before a comparison, `&&` and
    /// `||`.
    ZExpression ZParser::parse_comparison_operand() {
        return this->parse_binary(BitOr, nullptr);
    }

    ZExpression ZParser::parse_prefix() {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        const auto     begin = this->here().begin;
        PrefixOperator op;

        switch (this->kind()) {
            case ZTokenKind::Minus:
                op = PrefixOperator::Neg;
                this->take();
                break;
            case ZTokenKind::Tilde:
                op = PrefixOperator::BNeg;
                this->take();
                break;
            case ZTokenKind::PlusPlus:
                op = PrefixOperator::AddAdd;
                this->take();
                break;
            case ZTokenKind::MinusMinus:
                op = PrefixOperator::SubSub;
                this->take();
                break;
            case ZTokenKind::AmpOp:
                op = PrefixOperator::AddrOf;
                this->take();
                break;
            case ZTokenKind::AsteriskOp:
                op = PrefixOperator::Deref;
                this->take();
                break;
            case ZTokenKind::Exclam:
            case ZTokenKind::DExclam:
                op = PrefixOperator::LNeg;
                this->accept_first(ZTokenKind::Exclam);
                break;
            case ZTokenKind::Const:
                op = PrefixOperator::ConstAddrOf;
                this->take();
                if (!this->expect(
                        ZTokenKind::AmpOp,
                        "Expected '&>' after 'const' in an expression.")) {
                    return nullptr;
                }
                break;
            default:
                return this->parse_postfix(nullptr);
        }

        auto operand = this->parse_prefix();
        if (operand == nullptr) return nullptr;
        return this->make<Expressions::PrefixExpression<ZOffsetType>>(
            begin, std::move(operand), op);
    }

    ZExpression ZParser::parse_postfix(ZExpression seed) {
        // While this holds, `left` is a type_path and a `{` starts a struct
        // literal: IDENTIFIER [ turbofish ] ( "::" IDENTIFIER [ turbofish ] )*
        bool is_type_path = seed == nullptr && this->at(ZTokenKind::Identifier);
        // The last segment of the path already has its arguments.
        bool has_arguments = false;

        auto left = seed == nullptr ? this->parse_primary() : std::move(seed);

        while (left != nullptr) {
            const auto begin = left->location().begin;

            if (is_type_path && this->at(ZTokenKind::LBrace)) {
                left         = this->parse_struct_literal(std::move(left));
                is_type_path = false;
                continue;
            }

            if (this->accept(ZTokenKind::ColonColon)) {
                if (this->at(ZTokenKind::Lesser)) {
                    auto arguments = this->parse_generic_args();
                    if (!arguments) return nullptr;
                    is_type_path  = is_type_path && !has_arguments;
                    has_arguments = true;
                    left          = this->make<
                        ZExpressions::TurbofishExpressionNode<ZOffsetType>>(
                        begin, std::move(left), std::move(*arguments));
                    continue;
                }

                auto member = this->parse_identifier_atomic(
                    "Expected a name or '<' after '::'.");
                if (member == nullptr) return nullptr;
                has_arguments = false;
                left =
                    this->make<ZExpressions::PathExpressionNode<ZOffsetType>>(
                        begin, std::move(left), std::move(member));
                continue;
            }

            is_type_path = false;

            // Also the first half of `?&`, `?|` and `?!`.
            if (this->accept_first(ZTokenKind::Qmark)) {
                left = this->make<Expressions::SuffixExpression<ZOffsetType>>(
                    begin, std::move(left), SuffixOperator::Propagate);
                continue;
            }

            switch (this->kind()) {
                case ZTokenKind::PlusPlus:
                    this->take();
                    left =
                        this->make<Expressions::SuffixExpression<ZOffsetType>>(
                            begin, std::move(left), SuffixOperator::AddAdd);
                    break;
                case ZTokenKind::MinusMinus:
                    this->take();
                    left =
                        this->make<Expressions::SuffixExpression<ZOffsetType>>(
                            begin, std::move(left), SuffixOperator::SubSub);
                    break;
                case ZTokenKind::DExclam:
                    this->take();
                    left =
                        this->make<Expressions::SuffixExpression<ZOffsetType>>(
                            begin, std::move(left), SuffixOperator::Unwrap);
                    break;

                case ZTokenKind::LParen: {
                    this->take();
                    std::vector<ZExpression> arguments;
                    if (!this->parse_list(
                            ZTokenKind::RParen, {true, true},
                            "Expected ',' or ')' after the argument.", [&] {
                                auto argument = this->parse_expression();
                                if (argument == nullptr) return false;
                                arguments.push_back(std::move(argument));
                                return true;
                            })) {
                        return nullptr;
                    }
                    left = this->make<
                        Expressions::CallAccessExpression<ZOffsetType>>(
                        begin, std::move(left), std::move(arguments));
                    break;
                }

                case ZTokenKind::LBrak: {
                    this->take();
                    auto index = this->parse_expression();
                    if (index == nullptr ||
                        !this->expect(ZTokenKind::RBrak,
                                      "Expected ']' after the index.")) {
                        return nullptr;
                    }
                    left = this->make<
                        Expressions::IndexAccessExpression<ZOffsetType>>(
                        begin, std::move(left), std::move(index));
                    break;
                }

                case ZTokenKind::Dot: {
                    this->take();
                    auto member = this->parse_identifier_atomic(
                        "Expected a member name after '.'.");
                    if (member == nullptr) return nullptr;
                    left = this->make<
                        Expressions::MemberAccessExpression<ZOffsetType>>(
                        begin, std::move(left), std::move(member));
                    break;
                }

                default:
                    return left;
            }
        }

        return left;
    }

    ZExpression ZParser::parse_primary() {
        const auto begin = this->here().begin;

        switch (this->kind()) {
            case ZTokenKind::Null:
            case ZTokenKind::True:
            case ZTokenKind::False:
            case ZTokenKind::Numeric:
            case ZTokenKind::String:
            case ZTokenKind::Char:
                return this->make<PrimaryExpression>(
                    begin, this->parse_literal_atomic());

            case ZTokenKind::LBrak: {
                auto array = this->parse_array_literal();
                if (array == nullptr) return nullptr;
                return this->make<PrimaryExpression>(begin, std::move(array));
            }

            case ZTokenKind::Identifier:
            case ZTokenKind::Self:
                this->take();
                return this->make<PrimaryExpression>(
                    begin,
                    this->make<AST::Atomics::Identifier<ZOffsetType>>(begin));

            case ZTokenKind::LParen: {
                this->take();
                auto inner = this->parse_expression();
                if (inner == nullptr ||
                    !this->expect(ZTokenKind::RParen,
                                  "Expected ')' after the expression.")) {
                    return nullptr;
                }
                return this->make<Expressions::GroupExpression<ZOffsetType>>(
                    begin, std::move(inner));
            }

            case ZTokenKind::Func:
                return this->parse_function();

            case ZTokenKind::If:
            case ZTokenKind::Loop:
                return this->parse_conditional();

            case ZTokenKind::ColonEqual:
            case ZTokenKind::QAmp:
            case ZTokenKind::QPipe:
            case ZTokenKind::QExclam:
            case ZTokenKind::AtSign:
            case ZTokenKind::DAtSign:
            case ZTokenKind::AtColon:
            case ZTokenKind::Hash:
                return this->fail(ZParserDiagnosticKind::ErrorReservedToken,
                                  "This token is reserved.");

            default:
                return this->fail(
                    ZParserDiagnosticKind::ErrorExpectedExpression,
                    "Expected an expression.");
        }
    }

    ZExpression ZParser::parse_function() {
        const auto begin = this->here().begin;

        auto head = this->parse_function_head(GenericsMode::Allowed);
        if (!head) return nullptr;
        auto body = this->parse_block_statement();
        if (body == nullptr) return nullptr;

        return this->make<ZExpressions::FunctionExpressionNode<ZOffsetType>>(
            begin, std::move(head->generics), std::move(head->params),
            std::move(head->return_type), std::move(body));
    }

    ZExpression ZParser::parse_struct_literal(ZExpression type) {
        const auto begin = type->location().begin;
        this->take();  // consume '{'

        std::vector<ZExpressions::FieldInitializer<ZOffsetType>> fields;
        const auto parse_field = [&] {
            const auto field_begin = this->here().begin;

            auto name = this->parse_identifier_atomic("Expected a field name.");
            if (name == nullptr ||
                !this->expect(ZTokenKind::Colon,
                              "Expected ':' and a value after the field "
                              "name.")) {
                return false;
            }
            auto value = this->parse_expression();
            if (value == nullptr) return false;

            fields.push_back(
                this->make<ZExpressions::FieldInitializerNode<ZOffsetType>>(
                    field_begin, std::move(name), std::move(value)));
            return true;
        };

        if (!this->parse_list(ZTokenKind::RBrace, {true, true},
                              "Expected ',' or '}' after the field.",
                              parse_field)) {
            return nullptr;
        }
        return this
            ->make<ZExpressions::StructLiteralExpressionNode<ZOffsetType>>(
                begin, std::move(type), std::move(fields));
    }
}  // namespace Z::Zaban::Langs::ZLang
