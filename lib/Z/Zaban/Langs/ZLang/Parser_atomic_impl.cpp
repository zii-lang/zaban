#include <Z/Zaban/AST/Atomics/Identifier.hpp>
#include <Z/Zaban/AST/Atomics/Literal.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    using Literal     = AST::Atomics::Literal<ZOffsetType>;
    using LiteralKind = AST::Atomics::LiteralKind;

    /// Every literal that is a single token.
    ZAtomic ZParser::parse_literal_atomic() {
        const auto begin   = this->here().begin;
        const auto literal = this->kind();

        switch (literal) {
            case ZTokenKind::Null:
                this->take();
                return this->make<Literal>(begin, LiteralKind::Null);
            case ZTokenKind::True:
            case ZTokenKind::False:
                this->take();
                return this->make<Literal>(begin, LiteralKind::Boolean,
                                           literal == ZTokenKind::True);
            case ZTokenKind::Numeric:
                this->take();
                return this->make<Literal>(begin, LiteralKind::Numeric);
            case ZTokenKind::String:
                this->take();
                return this->make<Literal>(begin, LiteralKind::String);
            case ZTokenKind::Char:
                this->take();
                return this->make<Literal>(begin, LiteralKind::Char);
            default:
                return this->fail(
                    ZParserDiagnosticKind::ErrorExpectedExpression,
                    "Expected a literal.");
        }
    }

    ZAtomic ZParser::parse_array_literal(bool* trailing_comma) {
        const auto begin = this->here().begin;
        this->take();  // consume '['

        std::vector<ZExpression> elements;
        if (!this->parse_list(
                ZTokenKind::RBrak, {true, true},
                "Expected ',' or ']' in the array.",
                [&] {
                    auto element = this->parse_expression();
                    if (element == nullptr) return false;
                    elements.push_back(std::move(element));
                    return true;
                },
                trailing_comma)) {
            return nullptr;
        }

        return this->make<Literal>(begin, LiteralKind::Array,
                                   std::move(elements));
    }

    ZAtomic ZParser::parse_identifier_atomic(std::string_view reason) {
        const auto begin = this->here().begin;
        if (!this->accept(ZTokenKind::Identifier)) {
            return this->fail(ZParserDiagnosticKind::ErrorExpectedIdentifier,
                              reason);
        }
        return this->make<AST::Atomics::Identifier<ZOffsetType>>(begin);
    }

    std::optional<std::vector<ZAtomic>> ZParser::parse_path_tail(
        ZAtomic first) {
        std::vector<ZAtomic> path{std::move(first)};

        while (this->accept(ZTokenKind::ColonColon)) {
            auto segment =
                this->parse_identifier_atomic("Expected a name after '::'.");
            if (segment == nullptr) return std::nullopt;
            path.push_back(std::move(segment));
        }

        return path;
    }
}  // namespace Z::Zaban::Langs::ZLang
