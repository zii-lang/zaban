#include <Z/Zaban/AST/Declaration.hpp>
#include <Z/Zaban/AST/Declarations/LetDeclaration.hpp>
#include <Z/Zaban/AST/Declarations/TypeDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/EnforceDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/SignatureDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/TraitDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Declarations/UseDeclaration.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    namespace ZDeclarations = AST::ZLang::Declarations;

    using FunctionItem   = AST::ZLang::FunctionItemNode<ZOffsetType>;
    using AssociatedType = AST::ZLang::AssociatedTypeItemNode<ZOffsetType>;

    /// Marks a declaration `pub` and stretches it back over the keyword.
    static ZDeclaration make_public(ZDeclaration declaration,
                                    ZOffsetType  begin) {
        if (declaration != nullptr) {
            declaration->set_public(true);
            declaration->set_location(
                OffsetRange<ZOffsetType>(begin, declaration->location().end));
        }
        return declaration;
    }

    ZDeclaration ZParser::parse_declaration() {
        const auto begin     = this->here().begin;
        const bool is_public = this->accept(ZTokenKind::Pub);

        ZDeclaration declaration;
        switch (this->kind()) {
            case ZTokenKind::Let:
                declaration = this->parse_let_declaration();
                break;
            case ZTokenKind::Type:
                declaration =
                    this->parse_type_declaration(DeclarationMode::Source);
                break;
            case ZTokenKind::Trait:
                declaration = this->parse_trait_declaration();
                break;
            case ZTokenKind::Enforce:
            case ZTokenKind::Use:
                if (is_public) {
                    return this->fail(
                        ZParserDiagnosticKind::ErrorPubNotAllowed,
                        "'pub' cannot be applied to 'enforce' or 'use'.");
                }
                return this->at(ZTokenKind::Use)
                           ? this->parse_use_declaration()
                           : this->parse_enforce_declaration(
                                 DeclarationMode::Source);
            default:
                return this->fail(
                    ZParserDiagnosticKind::ErrorExpectedDeclaration,
                    "Expected 'let', 'type' or 'trait' after 'pub'.");
        }

        return is_public ? make_public(std::move(declaration), begin)
                         : declaration;
    }

    ZDeclaration ZParser::parse_let_declaration() {
        const auto begin = this->here().begin;
        this->take();  // consume 'let'
        const bool is_const = this->accept(ZTokenKind::Const);

        auto name = this->parse_identifier_atomic("Expected a variable name.");
        if (name == nullptr) return nullptr;

        ZAnnotation annotation;
        if (this->accept(ZTokenKind::Colon)) {
            annotation = this->parse_annotation();
            if (annotation == nullptr) return nullptr;
        }

        ZExpression initializer;
        if (this->accept(ZTokenKind::Equal)) {
            initializer = this->parse_expression();
            if (initializer == nullptr) return nullptr;
        }

        return this->make<AST::Declarations::LetDeclaration<ZOffsetType>>(
            begin, std::move(name), std::move(annotation),
            std::move(initializer), is_const);
    }

    ZDeclaration ZParser::parse_type_declaration(DeclarationMode mode) {
        const auto begin = this->here().begin;
        this->take();  // consume 'type'

        auto name = this->parse_identifier_atomic("Expected a type name.");
        if (name == nullptr) return nullptr;

        // Without a body the type is opaque.
        ZAnnotation body;
        if (this->accept(ZTokenKind::Equal)) {
            body = this->parse_type_body(mode);
            if (body == nullptr) return nullptr;
        }

        return this->make<AST::Declarations::TypeDeclaration<ZOffsetType>>(
            begin, std::move(name), std::move(body));
    }

    template<std::invocable F>
    std::optional<std::vector<ZItem>> ZParser::parse_items(F parse_item) {
        std::vector<ZItem> items;
        while (!this->accept(ZTokenKind::RBrace)) {
            auto item = parse_item();
            if (item == nullptr ||
                !this->expect(ZTokenKind::Semicolon,
                              "Expected ';' after the item.")) {
                return std::nullopt;
            }
            items.push_back(std::move(item));
        }
        return items;
    }

    ZDeclaration ZParser::parse_trait_declaration() {
        const auto begin = this->here().begin;
        this->take();  // consume 'trait'

        auto name = this->parse_identifier_atomic("Expected a trait name.");
        if (name == nullptr ||
            !this->expect(ZTokenKind::Lesser,
                          "Expected '<': a trait has at least one type "
                          "parameter.")) {
            return nullptr;
        }

        ZGenerics  params;
        const auto parse_one = [&] {
            const auto param_begin = this->here().begin;
            auto       param =
                this->parse_identifier_atomic("Expected a type parameter.");
            if (param == nullptr) return false;

            if (this->at(ZTokenKind::Colon)) {
                this->fail(ZParserDiagnosticKind::ErrorTraitParameterBound,
                           "A trait parameter cannot have a bound.");
                return false;
            }
            params.push_back(
                this->make<AST::ZLang::GenericParameterNode<ZOffsetType>>(
                    param_begin, std::move(param)));
            return true;
        };

        if (!this->parse_list(ZTokenKind::Greater, {false, false},
                              "Expected ',' or '>' after the type parameter.",
                              parse_one) ||
            !this->expect(ZTokenKind::LBrace,
                          "Expected '{' after the trait parameters.")) {
            return nullptr;
        }

        auto items =
            this->parse_items([this] { return this->parse_trait_item(); });
        if (!items) return nullptr;

        return this->make<ZDeclarations::TraitDeclarationNode<ZOffsetType>>(
            begin, std::move(name), std::move(params), std::move(*items));
    }

    ZItem ZParser::parse_trait_item() {
        const auto begin = this->here().begin;

        if (this->accept(ZTokenKind::Type)) {
            auto name = this->parse_identifier_atomic(
                "Expected the name of the associated type.");
            if (name == nullptr) return nullptr;

            std::vector<ZAnnotation> bounds;
            if (this->accept(ZTokenKind::Colon)) {
                auto list = this->parse_bound_list();
                if (!list) return nullptr;
                bounds = std::move(*list);
            }
            return this->make<AssociatedType>(begin, std::move(name),
                                              std::move(bounds), nullptr);
        }

        auto name = this->parse_identifier_atomic("Expected a method name.");
        if (name == nullptr ||
            !this->expect(ZTokenKind::Colon,
                          "Expected ':' after the method name.")) {
            return nullptr;
        }
        auto head = this->parse_function_head(GenericsMode::Forbidden);
        if (!head) return nullptr;

        return this->make<FunctionItem>(begin, std::move(name),
                                        std::move(head->params),
                                        std::move(head->return_type));
    }

    ZDeclaration ZParser::parse_enforce_declaration(DeclarationMode mode) {
        const auto begin = this->here().begin;
        this->take();  // consume 'enforce'

        auto generics = this->parse_optional_generic_params();
        if (!generics) return nullptr;

        auto trait = this->parse_identifier_atomic("Expected a trait name.");
        if (trait == nullptr) return nullptr;

        std::vector<ZAnnotation> arguments;
        if (this->at(ZTokenKind::Lesser)) {
            auto list = this->parse_generic_args();
            if (!list) return nullptr;
            arguments = std::move(*list);
        }

        if (!this->expect(ZTokenKind::For,
                          "Expected 'for' after the trait name.")) {
            return nullptr;
        }
        auto target = this->parse_annotation();
        if (target == nullptr) return nullptr;

        // Only a signature file may leave the braces out.
        std::vector<ZItem> items;
        if (mode == DeclarationMode::Source || this->at(ZTokenKind::LBrace)) {
            if (!this->expect(ZTokenKind::LBrace,
                              "Expected '{' after the enforced type.")) {
                return nullptr;
            }
            auto list = this->parse_items(
                [this, mode] { return this->parse_enforce_item(mode); });
            if (!list) return nullptr;
            items = std::move(*list);
        }

        return this->make<ZDeclarations::EnforceDeclarationNode<ZOffsetType>>(
            begin, std::move(*generics), std::move(trait), std::move(arguments),
            std::move(target), std::move(items));
    }

    ZItem ZParser::parse_enforce_item(DeclarationMode mode) {
        const auto begin = this->here().begin;

        if (this->accept(ZTokenKind::Type)) {
            auto name = this->parse_identifier_atomic(
                "Expected the name of the associated type.");
            if (name == nullptr ||
                !this->expect(ZTokenKind::Equal,
                              "Expected '=' and the associated type.")) {
                return nullptr;
            }
            auto definition = this->parse_annotation();
            if (definition == nullptr) return nullptr;
            return this->make<AssociatedType>(begin, std::move(name),
                                              std::vector<ZAnnotation>{},
                                              std::move(definition));
        }

        if (mode == DeclarationMode::Signature) {
            return this->fail(ZParserDiagnosticKind::ErrorExpectedToken,
                              "An enforce in a signature file lists only "
                              "associated types.");
        }

        auto name = this->parse_identifier_atomic("Expected a method name.");
        if (name == nullptr ||
            !this->expect(ZTokenKind::Colon,
                          "Expected ':' after the method name.")) {
            return nullptr;
        }
        auto head = this->parse_function_head(GenericsMode::Forbidden);
        if (!head) return nullptr;
        auto body = this->parse_block_statement();
        if (body == nullptr) return nullptr;

        return this->make<FunctionItem>(
            begin, std::move(name), std::move(head->params),
            std::move(head->return_type), std::move(body));
    }

    ZDeclaration ZParser::parse_use_declaration() {
        const auto begin = this->here().begin;
        this->take();  // consume 'use'

        auto first = this->parse_identifier_atomic("Expected a module path.");
        if (first == nullptr) return nullptr;

        ZAtomic alias;
        if (this->accept(ZTokenKind::Equal)) {
            alias = std::move(first);
            first = this->parse_identifier_atomic("Expected a module path.");
            if (first == nullptr) return nullptr;
        }

        auto path = this->parse_path_tail(std::move(first));
        if (!path) return nullptr;

        return this->make<ZDeclarations::UseDeclarationNode<ZOffsetType>>(
            begin, std::move(alias), std::move(*path));
    }

    ZDeclaration ZParser::parse_signature_item() {
        const auto begin = this->here().begin;

        switch (this->kind()) {
            case ZTokenKind::Use:
                return this->parse_use_declaration();
            case ZTokenKind::Enforce:
                return this->parse_enforce_declaration(
                    DeclarationMode::Signature);
            case ZTokenKind::Pub:
                break;
            default:
                return this->fail(
                    ZParserDiagnosticKind::ErrorExpectedDeclaration,
                    "A signature file lists only 'use', 'enforce' and 'pub' "
                    "items.");
        }
        this->take();  // consume 'pub'

        ZDeclaration declaration;
        switch (this->kind()) {
            case ZTokenKind::Type:
                declaration =
                    this->parse_type_declaration(DeclarationMode::Signature);
                break;
            case ZTokenKind::Trait:
                declaration = this->parse_trait_declaration();
                break;
            case ZTokenKind::Identifier:
                declaration = this->parse_signature_function();
                break;
            default:
                return this->fail(
                    ZParserDiagnosticKind::ErrorExpectedDeclaration,
                    "Expected 'type', 'trait' or a function name after "
                    "'pub'.");
        }
        return make_public(std::move(declaration), begin);
    }

    ZDeclaration ZParser::parse_signature_function() {
        const auto begin = this->here().begin;

        auto name = this->parse_identifier_atomic("Expected a function name.");
        if (name == nullptr ||
            !this->expect(ZTokenKind::Colon,
                          "Expected ':' after the function name.")) {
            return nullptr;
        }
        auto head = this->parse_function_head(GenericsMode::Allowed);
        if (!head) return nullptr;

        return this->make<ZDeclarations::SignatureDeclarationNode<ZOffsetType>>(
            begin, std::move(name), std::move(head->generics),
            std::move(head->params), std::move(head->return_type));
    }
}  // namespace Z::Zaban::Langs::ZLang
