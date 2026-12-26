#include <Z/Zaban/AST/Atomics/Identifier.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    using ParameterNode = AST::ParameterNode<ZOffsetType>;

    ZParameter ZParser::parse_param() {
        const auto begin = this->here().begin;

        if (this->accept(ZTokenKind::DDot)) {
            auto name = this->parse_identifier_atomic(
                "Expected a name after '..' in the parameter list.");
            if (name == nullptr) return nullptr;
            return this->make<ParameterNode>(begin, std::move(name), true);
        }

        ZAtomic name;
        if (this->accept(ZTokenKind::Self)) {
            // `self` is a keyword, so its spelling alone tells it apart from
            // any other name. Whether it is legal here is a static check (R8).
            name = this->make<AST::Atomics::Identifier<ZOffsetType>>(begin);
        } else {
            name = this->parse_identifier_atomic("Expected a parameter name.");
            if (name == nullptr) return nullptr;
        }

        ZAnnotation annotation;
        if (this->accept(ZTokenKind::Colon)) {
            annotation = this->parse_annotation();
            if (annotation == nullptr) return nullptr;
        }

        if (this->at(ZTokenKind::Equal)) {
            return this->fail(
                ZParserDiagnosticKind::ErrorDefaultParameter,
                "A parameter cannot have a default value. Functions are "
                "curried, so f(x) is a partial application.");
        }

        return this->make<ParameterNode>(begin, std::move(name),
                                         std::move(annotation));
    }

    std::optional<std::vector<ZParameter>> ZParser::parse_param_list() {
        if (!this->expect(ZTokenKind::LParen,
                          "Expected '(' before the parameters.")) {
            return std::nullopt;
        }

        std::vector<ZParameter> params;
        if (!this->parse_list(ZTokenKind::RParen, {true, true},
                              "Expected ',' or ')' after the parameter.", [&] {
                                  auto param = this->parse_param();
                                  if (param == nullptr) return false;
                                  params.push_back(std::move(param));
                                  return true;
                              })) {
            return std::nullopt;
        }
        return params;
    }

    std::optional<ZParser::FunctionHead> ZParser::parse_function_head(
        GenericsMode mode) {
        if (!this->expect(ZTokenKind::Func, "Expected 'func'.")) {
            return std::nullopt;
        }

        if (mode == GenericsMode::Forbidden && this->at(ZTokenKind::Lesser)) {
            this->fail(ZParserDiagnosticKind::ErrorUnexpectedGenerics,
                       "A trait method cannot have its own type parameters.");
            return std::nullopt;
        }

        auto generics = this->parse_optional_generic_params();
        if (!generics) return std::nullopt;

        auto params = this->parse_param_list();
        if (!params) return std::nullopt;

        ZAnnotation return_type;
        if (this->accept(ZTokenKind::Colon)) {
            return_type = this->parse_annotation();
            if (return_type == nullptr) return std::nullopt;
        }

        return FunctionHead{std::move(*generics), std::move(*params),
                            std::move(return_type)};
    }

    std::optional<ZGenerics> ZParser::parse_optional_generic_params() {
        if (!this->at(ZTokenKind::Lesser)) return ZGenerics{};
        return this->parse_generic_params();
    }

    std::optional<ZGenerics> ZParser::parse_generic_params() {
        this->take();  // consume '<'

        ZGenerics  generics;
        const auto parse_one = [&] {
            const auto begin = this->here().begin;
            auto       name =
                this->parse_identifier_atomic("Expected a type parameter.");
            if (name == nullptr) return false;

            std::vector<ZAnnotation> bounds;
            if (this->accept(ZTokenKind::Colon)) {
                auto list = this->parse_bound_list();
                if (!list) return false;
                bounds = std::move(*list);
            }

            ZAnnotation default_type;
            if (this->accept(ZTokenKind::Equal)) {
                default_type = this->parse_annotation();
                if (default_type == nullptr) return false;
            }

            generics.push_back(
                this->make<AST::ZLang::GenericParameterNode<ZOffsetType>>(
                    begin, std::move(name), std::move(bounds),
                    std::move(default_type)));
            return true;
        };

        if (!this->parse_list(ZTokenKind::Greater, {false, true},
                              "Expected ',' or '>' after the type parameter.",
                              parse_one)) {
            return std::nullopt;
        }
        return generics;
    }

    std::optional<std::vector<ZAnnotation>> ZParser::parse_generic_args() {
        this->take();  // consume '<'

        std::vector<ZAnnotation> arguments;
        if (!this->parse_list(ZTokenKind::Greater, {false, true},
                              "Expected ',' or '>' after the type argument.",
                              [&] {
                                  auto argument = this->parse_annotation();
                                  if (argument == nullptr) return false;
                                  arguments.push_back(std::move(argument));
                                  return true;
                              })) {
            return std::nullopt;
        }
        return arguments;
    }

    std::optional<std::vector<ZAnnotation>> ZParser::parse_bound_list() {
        std::vector<ZAnnotation> bounds;
        do {
            auto bound = this->parse_annotation();
            if (bound == nullptr) return std::nullopt;
            bounds.push_back(std::move(bound));
        } while (this->accept(ZTokenKind::Plus));
        return bounds;
    }
}  // namespace Z::Zaban::Langs::ZLang
