#include <Z/Zaban/Langs/ZLang/AST/Pattern.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    ZPattern ZParser::parse_pattern() {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        const auto begin = this->here().begin;

        switch (this->kind()) {
            case ZTokenKind::Identifier:
                return this->parse_name_pattern();

            case ZTokenKind::Minus:
                this->take();
                if (!this->at(ZTokenKind::Numeric)) {
                    return this->fail(
                        ZParserDiagnosticKind::ErrorExpectedPattern,
                        "Expected a number after '-' in the pattern.");
                }
                return this->make<AST::ZLang::LiteralPatternNode<ZOffsetType>>(
                    begin, this->parse_literal_atomic(), true);

            case ZTokenKind::Null:
            case ZTokenKind::True:
            case ZTokenKind::False:
            case ZTokenKind::Numeric:
            case ZTokenKind::String:
            case ZTokenKind::Char:
                return this->make<AST::ZLang::LiteralPatternNode<ZOffsetType>>(
                    begin, this->parse_literal_atomic(), false);

            default:
                return this->fail(ZParserDiagnosticKind::ErrorExpectedPattern,
                                  "Expected a pattern.");
        }
    }

    ZPattern ZParser::parse_name_pattern() {
        using Node = AST::ZLang::NamePatternNode<ZOffsetType>;

        const auto begin = this->here().begin;
        auto       path  = this->parse_path_tail(
            this->parse_identifier_atomic("Expected a pattern."));
        if (!path) return nullptr;

        if (this->accept(ZTokenKind::LParen)) {
            std::vector<ZPattern> arguments;
            if (!this->parse_list(ZTokenKind::RParen, {true, true},
                                  "Expected ',' or ')' after the pattern.",
                                  [&] {
                                      auto argument = this->parse_pattern();
                                      if (argument == nullptr) return false;
                                      arguments.push_back(std::move(argument));
                                      return true;
                                  })) {
                return nullptr;
            }
            return this->make<Node>(begin, std::move(*path),
                                    std::move(arguments));
        }

        if (this->accept(ZTokenKind::LBrace)) {
            std::vector<AST::ZLang::FieldPattern<ZOffsetType>> fields;

            const auto parse_field = [&] {
                auto name =
                    this->parse_identifier_atomic("Expected a field name.");
                if (name == nullptr) return false;

                ZPattern pattern;
                if (this->accept(ZTokenKind::Colon)) {
                    pattern = this->parse_pattern();
                    if (pattern == nullptr) return false;
                }
                fields.push_back({std::move(name), std::move(pattern)});
                return true;
            };

            if (!this->parse_list(ZTokenKind::RBrace, {true, true},
                                  "Expected ',' or '}' after the field.",
                                  parse_field)) {
                return nullptr;
            }
            return this->make<Node>(begin, std::move(*path), std::move(fields));
        }

        return this->make<Node>(begin, std::move(*path));
    }
}  // namespace Z::Zaban::Langs::ZLang
