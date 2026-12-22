#pragma once

#include <gtest/gtest.h>

#include <Z/Zaban/AST/Annotations/ArrayAnnotation.hpp>
#include <Z/Zaban/AST/Annotations/ChainAnnotation.hpp>
#include <Z/Zaban/AST/Annotations/PointerAnnotation.hpp>
#include <Z/Zaban/AST/Atomics/Literal.hpp>
#include <Z/Zaban/AST/Declarations/LetDeclaration.hpp>
#include <Z/Zaban/AST/Declarations/TypeDeclaration.hpp>
#include <Z/Zaban/AST/Expressions/AssignmentExpression.hpp>
#include <Z/Zaban/AST/Expressions/BinaryExpression.hpp>
#include <Z/Zaban/AST/Expressions/CallAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/GroupExpression.hpp>
#include <Z/Zaban/AST/Expressions/IndexAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/MemberAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrefixExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrimaryExpression.hpp>
#include <Z/Zaban/AST/Expressions/SuffixExpression.hpp>
#include <Z/Zaban/AST/Statements/BlockStatement.hpp>
#include <Z/Zaban/AST/Statements/DeclarationStatement.hpp>
#include <Z/Zaban/AST/Statements/ExpressionStatement.hpp>
#include <Z/Zaban/AST/Statements/FlowStatement.hpp>
#include <Z/Zaban/AST/Statements/LabelStatement.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/EnumAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/NamedAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/StructAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/EnforceDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/SignatureDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/TraitDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/UseDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/FunctionExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/IfExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/LoopExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/PathExpression.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Expressions/StructLiteralExpression.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace Z::Zaban::Tests {
    using namespace Z::Zaban::Langs::ZLang;

    /** Prints a ZLang module as S-expressions, one top-level statement per
     * line, so that a test can compare the shape of a whole tree.
     *
     * It also checks the source range of every node on the way: not empty, and
     * inside the range of its parent.
     */
    class AstPrinter {
       private:
        std::string_view                      m_source;
        std::vector<OffsetRange<ZOffsetType>> m_parents;

        template<typename T>
        static const T* as(const auto& node) {
            return dynamic_cast<const T*>(node.get());
        }

        template<typename F>
        std::string enter(const auto& node, F print) {
            const auto range = node->location();
            EXPECT_LT(range.begin, range.end) << "node without a source range";
            EXPECT_LE(range.end, m_source.size());
            if (!m_parents.empty()) {
                EXPECT_GE(range.begin, m_parents.back().begin)
                    << "starts before its parent: " << text(node);
                EXPECT_LE(range.end, m_parents.back().end)
                    << "ends after its parent: " << text(node);
            }
            m_parents.push_back(range);
            auto out = print();
            m_parents.pop_back();
            return out;
        }

        std::string text(const auto& node) const {
            const auto range = node->location();
            return std::string(
                m_source.substr(range.begin, range.end - range.begin));
        }

        template<typename F>
        static std::string join(const auto& list, std::string_view separator,
                                F print) {
            std::string out;
            bool        first = true;
            for (const auto& element: list) {
                if (!first) out += separator;
                first = false;
                out += print(element);
            }
            return out;
        }

        std::string path(const std::vector<ZAtomic>& segments) {
            return join(segments,
                        "::", [this](const auto& s) { return atomic(s); });
        }

        std::string types(const std::vector<ZAnnotation>& list) {
            if (list.empty()) return "";
            return "<" +
                   join(list, ",", [this](const auto& a) { return type(a); }) +
                   ">";
        }

        std::string generics(const ZGenerics& list) {
            if (list.empty()) return "";
            return "<" +
                   join(list, ",",
                        [this](const auto& param) {
                            return enter(param, [&] {
                                auto out = atomic(param->get_name());
                                if (!param->get_bounds().empty()) {
                                    out += ":" + join(param->get_bounds(), "+",
                                                      [this](const auto& b) {
                                                          return type(b);
                                                      });
                                }
                                if (param->get_default()) {
                                    out += "=" + type(param->get_default());
                                }
                                return out;
                            });
                        }) +
                   ">";
        }

        std::string parameter(const ZParameter& param) {
            return enter(param, [&] {
                std::string out;
                using Field =
                    AST::ZLang::Annotations::StructFieldNode<ZOffsetType>;
                if (const auto* f = as<Field>(param); f && f->is_private()) {
                    out += "private ";
                }
                if (param->is_vararg()) out += "..";
                if (param->get_name()) out += atomic(param->get_name());
                if (param->get_annotation()) {
                    if (param->get_name()) out += ":";
                    out += type(param->get_annotation());
                }
                if (param->get_initializer()) {
                    out += "=" + expression(param->get_initializer());
                }
                return out;
            });
        }

        std::string parameters(const auto& list) {
            return join(list, " ",
                        [this](const auto& p) { return parameter(p); });
        }

        std::string atomic(const ZAtomic& node) {
            return enter(node, [&] {
                using Literal = AST::Atomics::Literal<ZOffsetType>;
                auto* literal = dynamic_cast<Literal*>(node.get());
                if (literal != nullptr &&
                    literal->get_kind() == AST::Atomics::LiteralKind::Array) {
                    return "[" +
                           join(literal->get<std::vector<ZExpression>>(), " ",
                                [this](const auto& e) {
                                    return expression(e);
                                }) +
                           "]";
                }
                return text(node);
            });
        }

        static std::string_view compare(AST::BooleanOperator op) {
            using Op = AST::BooleanOperator;
            switch (op) {
                case Op::Eq:
                    return "==";
                case Op::Neq:
                    return "!=";
                case Op::Lt:
                    return "<";
                case Op::Gt:
                    return ">";
                case Op::Lte:
                    return "<=";
                case Op::Gte:
                    return ">=";
            }
            return "?";
        }

        std::string conditional(
            const AST::ZLang::Expressions::ConditionalExpressionNode<
                ZOffsetType>& node) {
            std::string out =
                node.condition_kind() ==
                        AST::ZLang::Expressions::ConditionalExpressionKind::Loop
                    ? "(loop"
                    : "(if";
            if (const auto& form = node.get_short_form()) {
                out += " " + expression(form->value);
                if (form->pattern) out += " is " + pattern(form->pattern);
                out += " => " + statement(form->body);
            }
            if (node.get_headers()) {
                out += " [" +
                       join(node.get_headers()->get_headers(), " ",
                            [this](const auto& e) { return expression(e); }) +
                       "]";
            }
            for (const auto& when: node.get_whens()) {
                out += enter(when, [&] {
                    return std::string(when->is_independent() ? " (when-all "
                                                              : " (when ") +
                           condition(when->get_condition()) + " => " +
                           statement(when->get_result()) + ")";
                });
            }
            if (const auto otherwise = node.get_else()) {
                out += enter(otherwise, [&] {
                    return " else => " + statement(otherwise->get_result());
                });
            }
            return out + ")";
        }

       public:
        explicit AstPrinter(std::string_view source) : m_source(source) {
        }

        std::string type(const ZAnnotation& node) {
            namespace A  = AST::Annotations;
            namespace ZA = AST::ZLang::Annotations;
            return enter(node, [&]() -> std::string {
                if (const auto* n =
                        as<ZA::NamedAnnotationNode<ZOffsetType>>(node)) {
                    return join(n->get_segments(), "::", [this](const auto& s) {
                        return atomic(s.name) + types(s.arguments);
                    });
                }
                if (const auto* n =
                        as<A::PointerAnnotation<ZOffsetType>>(node)) {
                    return (n->is_const() ? "const*" : "*") +
                           type(n->get_pointee());
                }
                if (const auto* n = as<A::ArrayAnnotation<ZOffsetType>>(node)) {
                    const auto element = type(n->get_element());
                    const bool grouped =
                        n->get_element()->get_annotation_kind() ==
                        AST::AnnotationKind::Pointer;
                    return (grouped ? "(" + element + ")" : element) + "[" +
                           expression(n->get_num_elements()) + "]";
                }
                if (const auto* n = as<A::ChainAnnotation<ZOffsetType>>(node)) {
                    return "(" + type(n->get_from()) + "->" +
                           type(n->get_to()) + ")";
                }
                if (node->get_annotation_kind() ==
                    AST::AnnotationKind::Vararg) {
                    return "..";
                }
                if (const auto* n =
                        as<ZA::StructAnnotationNode<ZOffsetType>>(node)) {
                    return "(struct" + generics(n->get_generics()) +
                           (n->is_abstract()
                                ? ")"
                                : " {" + parameters(n->get_fields()) + "})");
                }
                if (const auto* n =
                        as<ZA::EnumAnnotationNode<ZOffsetType>>(node)) {
                    return "(enum" +
                           (n->get_tag_type() ? ":" + type(n->get_tag_type())
                                              : "") +
                           (n->is_abstract()
                                ? ")"
                                : " {" + parameters(n->get_members()) + "})");
                }
                if (const auto* n =
                        as<ZA::VariantAnnotationNode<ZOffsetType>>(node)) {
                    auto out =
                        "(vari" + generics(n->get_generics()) +
                        (n->get_tag_type() ? ":" + type(n->get_tag_type())
                                           : "");
                    if (n->is_abstract()) return out + ")";
                    return out + " {" +
                           join(n->get_cases(), " ",
                                [this](const auto& c) {
                                    return variant_case(c);
                                }) +
                           "})";
                }
                return "<unknown type>";
            });
        }

        std::string variant_case(
            const AST::ZLang::Annotations::VariantCase<ZOffsetType>& node) {
            using Kind = AST::ZLang::Annotations::VariantPayloadKind;
            return enter(node, [&] {
                auto       out     = atomic(node->get_name());
                const auto payload = parameters(node->get_payload());
                if (node->get_payload_kind() == Kind::Fields) {
                    out += "{" + payload + "}";
                } else if (node->get_payload_kind() == Kind::Positional) {
                    out += "(" + payload + ")";
                }
                if (node->get_tag()) out += "=" + expression(node->get_tag());
                return out;
            });
        }

        std::string expression(const ZExpression& node) {
            namespace E  = AST::Expressions;
            namespace ZE = AST::ZLang::Expressions;
            return enter(node, [&]() -> std::string {
                if (const auto* n =
                        as<E::PrimaryExpression<ZOffsetType>>(node)) {
                    return atomic(n->get_value());
                }
                if (const auto* n = as<E::GroupExpression<ZOffsetType>>(node)) {
                    return "(group " + expression(n->inner()) + ")";
                }
                if (const auto* n =
                        as<E::BinaryExpression<ZOffsetType>>(node)) {
                    static constexpr std::string_view names[] = {
                        "*",  "/",  "%",  "+", "-", "<<", ">>", "<",  ">", "<=",
                        ">=", "==", "!=", "&", "^", "|",  "&&", "||", "??"};
                    return "(" +
                           std::string(names[static_cast<int>(n->get_op())]) +
                           " " + expression(n->get_left()) + " " +
                           expression(n->get_right()) + ")";
                }
                if (const auto* n =
                        as<E::AssignmentExpression<ZOffsetType>>(node)) {
                    static constexpr std::string_view names[] = {
                        "=",  "+=", "-=", "*=",  "/=", "%=",
                        "|=", "&=", "^=", "<<=", ">>="};
                    return "(" +
                           std::string(
                               names[static_cast<int>(n->get_operation())]) +
                           " " + expression(n->get_left()) + " " +
                           expression(std::get<ZExpression>(n->get_right())) +
                           ")";
                }
                if (const auto* n =
                        as<E::PrefixExpression<ZOffsetType>>(node)) {
                    static constexpr std::string_view names[] = {
                        "++", "--", "neg", "pos",    "~",
                        "!",  "*>", "&>",  "const&>"};
                    return "(" +
                           std::string(
                               names[static_cast<int>(n->get_operator())]) +
                           " " + expression(n->get_expr()) + ")";
                }
                if (const auto* n =
                        as<E::SuffixExpression<ZOffsetType>>(node)) {
                    static constexpr std::string_view names[] = {
                        "post++", "post--", "?", "!!"};
                    return "(" +
                           std::string(
                               names[static_cast<int>(n->get_operator())]) +
                           " " + expression(n->get_expr()) + ")";
                }
                if (auto* n =
                        dynamic_cast<E::CallAccessExpression<ZOffsetType>*>(
                            node.get())) {
                    auto out = "(call " + expression(n->get_callee());
                    for (auto it = n->arg_begin(); it != n->arg_end(); ++it) {
                        out += " " + expression(*it);
                    }
                    return out + ")";
                }
                if (const auto* n =
                        as<E::IndexAccessExpression<ZOffsetType>>(node)) {
                    return "(index " + expression(n->expr()) + " " +
                           expression(n->access()) + ")";
                }
                if (const auto* n =
                        as<E::MemberAccessExpression<ZOffsetType>>(node)) {
                    return "(. " + expression(n->get_base()) + " " +
                           atomic(n->get_member()) + ")";
                }
                if (const auto* n =
                        as<ZE::PathExpressionNode<ZOffsetType>>(node)) {
                    return expression(n->get_base()) +
                           "::" + atomic(n->get_member());
                }
                if (const auto* n =
                        as<ZE::TurbofishExpressionNode<ZOffsetType>>(node)) {
                    return expression(n->get_base()) +
                           "::" + types(n->get_arguments());
                }
                if (const auto* n =
                        as<ZE::StructLiteralExpressionNode<ZOffsetType>>(
                            node)) {
                    return "(new " + expression(n->get_type()) + " {" +
                           join(n->get_fields(), " ",
                                [this](const auto& f) {
                                    return enter(f, [&] {
                                        return atomic(f->get_name()) + ":" +
                                               expression(f->get_value());
                                    });
                                }) +
                           "})";
                }
                if (auto* n =
                        dynamic_cast<ZE::FunctionExpressionNode<ZOffsetType>*>(
                            node.get())) {
                    const std::vector<ZParameter> params(n->arg_begin(),
                                                         n->arg_end());
                    return "(func" + generics(n->get_generics()) + " (" +
                           parameters(params) + ")" +
                           (n->get_return_type()
                                ? ":" + type(n->get_return_type())
                                : "") +
                           " " + statement(n->get_body()) + ")";
                }
                if (const auto* n =
                        as<ZE::ConditionalExpressionNode<ZOffsetType>>(node)) {
                    return conditional(*n);
                }
                return "<unknown expression>";
            });
        }

        std::string pattern(const ZPattern& node) {
            namespace P = AST::ZLang;
            return enter(node, [&]() -> std::string {
                if (const auto* n =
                        as<P::LiteralPatternNode<ZOffsetType>>(node)) {
                    return (n->is_negative() ? "-" : "") +
                           atomic(n->get_literal());
                }
                const auto* n   = as<P::NamePatternNode<ZOffsetType>>(node);
                auto        out = path(n->get_path());
                switch (n->get_arguments_kind()) {
                    case P::PatternArgumentsKind::None:
                        return out;
                    case P::PatternArgumentsKind::Positional:
                        return out + "(" +
                               join(n->get_positional(), " ",
                                    [this](const auto& p) {
                                        return pattern(p);
                                    }) +
                               ")";
                    case P::PatternArgumentsKind::Fields:
                        return out + "{" +
                               join(n->get_fields(), " ",
                                    [this](const auto& f) {
                                        return atomic(f.name) +
                                               (f.pattern
                                                    ? ":" + pattern(f.pattern)
                                                    : "");
                                    }) +
                               "}";
                }
                return "<unknown pattern>";
            });
        }

        std::string condition(const ZCondition& node) {
            namespace C      = AST::ZLang;
            const auto apply = [this](const auto& comparison) {
                return std::string(compare(comparison.op)) + " " +
                       expression(comparison.operand);
            };
            return enter(node, [&]() -> std::string {
                if (const auto* n =
                        as<C::ExpressionConditionNode<ZOffsetType>>(node)) {
                    return expression(n->get_expression());
                }
                if (const auto* n =
                        as<C::GroupConditionNode<ZOffsetType>>(node)) {
                    return "<" + condition(n->get_inner()) + ">";
                }
                if (const auto* n = as<C::HalfCondition<ZOffsetType>>(node)) {
                    return "(_ " + apply(n->get_comparison()) + ")";
                }
                if (const auto* n =
                        as<C::PatternConditionNode<ZOffsetType>>(node)) {
                    return "(" +
                           (n->get_subject() ? expression(n->get_subject())
                                             : "_") +
                           " is " + pattern(n->get_pattern()) + ")";
                }
                if (const auto* n =
                        as<C::ConditionCombinatorNode<ZOffsetType>>(node)) {
                    return std::string(
                               n->get_operator() ==
                                       C::ConditionCombinatorOperator::And
                                   ? "(and "
                                   : "(or ") +
                           condition(n->get_lhs()) + " " +
                           condition(n->get_rhs()) + ")";
                }
                const auto* n = as<C::FunctionConditionNode<ZOffsetType>>(node);
                std::string out = "(all-headers";
                if (const auto* exact =
                        as<C::ExactConditionNode<ZOffsetType>>(node)) {
                    out =
                        "([" +
                        join(exact->get_arguments(), " ",
                             [this](const auto& e) { return expression(e); }) +
                        "]";
                }
                out += " " + atomic(n->get_id());
                if (const auto& comparison = n->get_comparison()) {
                    out += " " + apply(*comparison);
                }
                return out + ")";
            });
        }

        std::string item(const ZItem& node) {
            return enter(node, [&] {
                using Function = AST::ZLang::FunctionItemNode<ZOffsetType>;
                if (const auto* n = as<Function>(node)) {
                    return "(" + atomic(n->get_name()) + " (" +
                           parameters(n->get_params()) + ")" +
                           (n->get_return_type()
                                ? ":" + type(n->get_return_type())
                                : "") +
                           (n->get_body() ? " " + statement(n->get_body())
                                          : "") +
                           ")";
                }
                const auto* n =
                    as<AST::ZLang::AssociatedTypeItemNode<ZOffsetType>>(node);
                auto out = "(type " + atomic(n->get_name());
                if (!n->get_bounds().empty()) {
                    out +=
                        ":" + join(n->get_bounds(), "+",
                                   [this](const auto& b) { return type(b); });
                }
                if (n->get_definition()) {
                    out += " = " + type(n->get_definition());
                }
                return out + ")";
            });
        }

        std::string items(const std::vector<ZItem>& list) {
            return " {" +
                   join(list, " ", [this](const auto& i) { return item(i); }) +
                   "})";
        }

        std::string declaration(const ZDeclaration& node) {
            namespace D  = AST::Declarations;
            namespace ZD = AST::ZLang::Declarations;
            return enter(node, [&]() -> std::string {
                const std::string open = node->is_public() ? "(pub " : "(";
                if (const auto* n = as<D::LetDeclaration<ZOffsetType>>(node)) {
                    return open + (n->is_const() ? "let-const " : "let ") +
                           atomic(n->get_identifier()) +
                           (n->get_annotation()
                                ? ":" + type(n->get_annotation())
                                : "") +
                           (n->get_initializer()
                                ? " " + expression(n->get_initializer())
                                : "") +
                           ")";
                }
                if (const auto* n = as<D::TypeDeclaration<ZOffsetType>>(node)) {
                    return open + "type " + atomic(n->get_id()) +
                           (n->get_annotation()
                                ? " " + type(n->get_annotation())
                                : "") +
                           ")";
                }
                if (const auto* n =
                        as<ZD::TraitDeclarationNode<ZOffsetType>>(node)) {
                    return open + "trait " + atomic(n->get_name()) +
                           generics(n->get_params()) + items(n->get_items());
                }
                if (const auto* n =
                        as<ZD::EnforceDeclarationNode<ZOffsetType>>(node)) {
                    return open + "enforce" + generics(n->get_generics()) +
                           " " + atomic(n->get_trait()) +
                           types(n->get_arguments()) + " for " +
                           type(n->get_target()) + items(n->get_items());
                }
                if (const auto* n =
                        as<ZD::UseDeclarationNode<ZOffsetType>>(node)) {
                    return open + "use " +
                           (n->get_alias() ? atomic(n->get_alias()) + "="
                                           : "") +
                           path(n->get_path()) + ")";
                }
                const auto* n =
                    as<ZD::SignatureDeclarationNode<ZOffsetType>>(node);
                return open + "sig " + atomic(n->get_name()) +
                       generics(n->get_generics()) + " (" +
                       parameters(n->get_params()) + ")" +
                       (n->get_return_type() ? ":" + type(n->get_return_type())
                                             : "") +
                       ")";
            });
        }

        std::string statement(const ZStatement& node) {
            namespace S = AST::Statements;
            return enter(node, [&]() -> std::string {
                if (const auto* n =
                        as<S::ExpressionStatement<ZOffsetType>>(node)) {
                    return expression(n->get());
                }
                if (const auto* n =
                        as<S::DeclarationStatement<ZOffsetType>>(node)) {
                    return declaration(n->get());
                }
                if (auto* n = dynamic_cast<S::BlockStatement<ZOffsetType>*>(
                        node.get())) {
                    const std::vector<ZStatement> body(n->stmt_begin(),
                                                       n->stmt_end());
                    return "{" +
                           join(
                               body, " ",
                               [this](const auto& s) { return statement(s); }) +
                           "}";
                }
                if (const auto* n = as<S::LabelStatement<ZOffsetType>>(node)) {
                    return "(label " + atomic(n->get_id()) + ")";
                }
                const auto* n = as<S::FlowStatement<ZOffsetType>>(node);
                static constexpr std::string_view names[] = {
                    "continue", "break", "goto", "return"};
                return "(" +
                       std::string(names[static_cast<int>(n->get_type())]) +
                       (n->has_label() ? " " + atomic(n->get_label()) : "") +
                       (n->has_return_expr() ? " " + expression(n->get_expr())
                                             : "") +
                       ")";
            });
        }

        std::string module(const ZModule& nodes) {
            return join(nodes, "\n", [this](const auto& node) {
                return statement(
                    std::static_pointer_cast<AST::StatementNode<ZOffsetType>>(
                        node));
            });
        }
    };
}  // namespace Z::Zaban::Tests
