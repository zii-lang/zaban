#include <Z/Zaban/AST/Annotations/ArrayAnnotation.hpp>
#include <Z/Zaban/AST/Annotations/ChainAnnotation.hpp>
#include <Z/Zaban/AST/Annotations/PointerAnnotation.hpp>
#include <Z/Zaban/AST/Annotations/VarargAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/EnumAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/NamedAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/StructAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Annotations/VariantAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    namespace Annotations  = AST::Annotations;
    namespace ZAnnotations = AST::ZLang::Annotations;

    using ParameterNode = AST::ParameterNode<ZOffsetType>;

    /// `T -> T -> T` means `T -> (T -> T)`.
    ZAnnotation ZParser::parse_annotation() {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        const auto begin = this->here().begin;
        auto       from  = this->parse_pointer_annotation();
        if (from == nullptr || !this->accept(ZTokenKind::Arrow)) return from;

        auto to = this->parse_annotation();
        if (to == nullptr) return nullptr;
        return this->make<Annotations::ChainAnnotation<ZOffsetType>>(
            begin, std::move(from), std::move(to));
    }

    ZAnnotation ZParser::parse_pointer_annotation() {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        const auto begin    = this->here().begin;
        const bool is_const = this->accept(ZTokenKind::Const);

        if (is_const && !this->at(ZTokenKind::Asterisk)) {
            return this->fail(ZParserDiagnosticKind::ErrorExpectedToken,
                              "Expected '*' after 'const' in a type.");
        }
        if (!this->accept(ZTokenKind::Asterisk)) {
            return this->parse_array_annotation();
        }

        auto pointee = this->parse_pointer_annotation();
        if (pointee == nullptr) return nullptr;
        return this->make<Annotations::PointerAnnotation<ZOffsetType>>(
            begin, std::move(pointee), is_const);
    }

    ZAnnotation ZParser::parse_array_annotation() {
        const auto begin = this->here().begin;
        auto       type  = this->parse_atom_annotation();

        while (type != nullptr && this->accept(ZTokenKind::LBrak)) {
            if (this->at(ZTokenKind::RBrak)) {
                return this->fail(ZParserDiagnosticKind::ErrorMissingArraySize,
                                  "An array type needs a size.");
            }

            auto size = this->parse_expression();
            if (size == nullptr ||
                !this->expect(ZTokenKind::RBrak,
                              "Expected ']' after the array size.")) {
                return nullptr;
            }
            type = this->make<Annotations::ArrayAnnotation<ZOffsetType>>(
                begin, std::move(type), std::move(size));
        }

        return type;
    }

    ZAnnotation ZParser::parse_atom_annotation() {
        const auto begin = this->here().begin;

        switch (this->kind()) {
            case ZTokenKind::Identifier:
                return this->parse_named_annotation();

            case ZTokenKind::DDot:
                this->take();
                return this->make<Annotations::VarargAnnotation<ZOffsetType>>(
                    begin);

            case ZTokenKind::LParen: {
                this->take();
                auto inner = this->parse_annotation();
                if (inner == nullptr ||
                    !this->expect(ZTokenKind::RParen,
                                  "Expected ')' after the type.")) {
                    return nullptr;
                }
                return inner;
            }

            case ZTokenKind::Struct:
            case ZTokenKind::Enum:
            case ZTokenKind::Vari:
                return this->fail(ZParserDiagnosticKind::ErrorAnonymousType,
                                  "struct, enum and vari are only allowed "
                                  "directly after 'type Name ='.");

            default:
                return this->fail(ZParserDiagnosticKind::ErrorExpectedType,
                                  "Expected a type.");
        }
    }

    ZAnnotation ZParser::parse_named_annotation() {
        const auto begin = this->here().begin;

        std::vector<ZAnnotations::TypeSegment<ZOffsetType>> segments;
        do {
            auto name = this->parse_identifier_atomic("Expected a type name.");
            if (name == nullptr) return nullptr;

            std::vector<ZAnnotation> arguments;
            if (this->at(ZTokenKind::Lesser)) {
                auto list = this->parse_generic_args();
                if (!list) return nullptr;
                arguments = std::move(*list);
            }
            segments.push_back({std::move(name), std::move(arguments)});
        } while (this->accept(ZTokenKind::ColonColon));

        return this->make<ZAnnotations::NamedAnnotationNode<ZOffsetType>>(
            begin, std::move(segments));
    }

    ZAnnotation ZParser::parse_type_body(DeclarationMode mode) {
        switch (this->kind()) {
            case ZTokenKind::Struct:
                return this->parse_struct_annotation(mode);
            case ZTokenKind::Enum:
                return this->parse_enum_annotation(mode);
            case ZTokenKind::Vari:
                return this->parse_variant_annotation(mode);
            default:
                return this->parse_annotation();
        }
    }

    ZAnnotation ZParser::parse_struct_annotation(DeclarationMode mode) {
        using Node = ZAnnotations::StructAnnotationNode<ZOffsetType>;

        const auto begin = this->here().begin;
        this->take();  // consume 'struct'

        auto generics = this->parse_optional_generic_params();
        if (!generics) return nullptr;

        std::vector<ZAnnotations::StructField<ZOffsetType>> fields;

        if (mode == DeclarationMode::Signature &&
            !this->at(ZTokenKind::LBrace)) {
            return this->make<Node>(begin, std::move(*generics),
                                    std::move(fields), true);
        }

        const auto parse_field = [&] {
            const auto field_begin = this->here().begin;
            const bool is_private  = this->accept(ZTokenKind::Private);

            auto name = this->parse_identifier_atomic("Expected a field name.");
            if (name == nullptr ||
                !this->expect(
                    ZTokenKind::Colon,
                    "Expected ':' and a type after the field name.")) {
                return false;
            }
            auto type = this->parse_annotation();
            if (type == nullptr) return false;

            ZExpression default_value;
            if (this->accept(ZTokenKind::Equal)) {
                default_value = this->parse_expression();
                if (default_value == nullptr) return false;
            }

            fields.push_back(
                this->make<ZAnnotations::StructFieldNode<ZOffsetType>>(
                    field_begin, std::move(name), std::move(type),
                    std::move(default_value), is_private));
            return true;
        };

        if (!this->expect(ZTokenKind::LBrace, "Expected '{' after 'struct'.") ||
            !this->parse_list(ZTokenKind::RBrace, {true, true},
                              "Expected ',' or '}' after the field.",
                              parse_field)) {
            return nullptr;
        }
        return this->make<Node>(begin, std::move(*generics), std::move(fields));
    }

    ZAnnotation ZParser::parse_enum_annotation(DeclarationMode mode) {
        using Node = ZAnnotations::EnumAnnotationNode<ZOffsetType>;

        const auto begin = this->here().begin;
        this->take();  // consume 'enum'

        std::vector<ZParameter> members;

        if (mode == DeclarationMode::Signature &&
            !this->at(ZTokenKind::LBrace) && !this->at(ZTokenKind::Colon)) {
            return this->make<Node>(begin, nullptr, std::move(members), true);
        }

        if (this->at(ZTokenKind::Lesser)) {
            return this->fail(ZParserDiagnosticKind::ErrorUnexpectedGenerics,
                              "An enum cannot have type parameters.");
        }

        ZAnnotation tag_type;
        if (this->accept(ZTokenKind::Colon)) {
            tag_type = this->parse_annotation();
            if (tag_type == nullptr) return nullptr;
        }

        const auto parse_member = [&] {
            const auto member_begin = this->here().begin;
            auto       name =
                this->parse_identifier_atomic("Expected an enum member.");
            if (name == nullptr) return false;

            ZExpression value;
            if (this->accept(ZTokenKind::Equal)) {
                value = this->parse_expression();
                if (value == nullptr) return false;
            }
            members.push_back(this->make<ParameterNode>(
                member_begin, std::move(name), std::move(value)));
            return true;
        };

        if (!this->expect(ZTokenKind::LBrace, "Expected '{' after 'enum'.") ||
            !this->parse_list(ZTokenKind::RBrace, {true, true},
                              "Expected ',' or '}' after the enum member.",
                              parse_member)) {
            return nullptr;
        }
        return this->make<Node>(begin, std::move(tag_type), std::move(members));
    }

    ZAnnotation ZParser::parse_variant_annotation(DeclarationMode mode) {
        using Node = ZAnnotations::VariantAnnotationNode<ZOffsetType>;

        const auto begin = this->here().begin;
        this->take();  // consume 'vari'

        auto generics = this->parse_optional_generic_params();
        if (!generics) return nullptr;

        std::vector<ZAnnotations::VariantCase<ZOffsetType>> cases;

        if (mode == DeclarationMode::Signature &&
            !this->at(ZTokenKind::LBrace) && !this->at(ZTokenKind::Colon)) {
            return this->make<Node>(begin, std::move(*generics), nullptr,
                                    std::move(cases), true);
        }

        ZAnnotation tag_type;
        if (this->accept(ZTokenKind::Colon)) {
            tag_type = this->parse_annotation();
            if (tag_type == nullptr) return nullptr;
        }

        if (!this->expect(ZTokenKind::LBrace, "Expected '{' after 'vari'.") ||
            !this->parse_list(ZTokenKind::RBrace, {true, true},
                              "Expected ',' or '}' after the case.", [&] {
                                  auto one = this->parse_variant_case();
                                  if (one == nullptr) return false;
                                  cases.push_back(std::move(one));
                                  return true;
                              })) {
            return nullptr;
        }
        return this->make<Node>(begin, std::move(*generics),
                                std::move(tag_type), std::move(cases));
    }

    ZAnnotations::VariantCase<ZOffsetType> ZParser::parse_variant_case() {
        using PayloadKind = ZAnnotations::VariantPayloadKind;

        const auto begin = this->here().begin;
        auto       name  = this->parse_identifier_atomic("Expected a case.");
        if (name == nullptr) return nullptr;

        auto                    payload_kind = PayloadKind::Unit;
        std::vector<ZParameter> payload;

        // A name is required in braces and only a label in parentheses.
        const auto parse_entry = [&] {
            const auto entry_begin = this->here().begin;
            ZAtomic    label;
            if (payload_kind == PayloadKind::Fields ||
                (this->at(ZTokenKind::Identifier) &&
                 this->kind(1) == ZTokenKind::Colon)) {
                label = this->parse_identifier_atomic("Expected a field name.");
                if (label == nullptr ||
                    !this->expect(
                        ZTokenKind::Colon,
                        "Expected ':' and a type after the field name.")) {
                    return false;
                }
            }

            auto type = this->parse_annotation();
            if (type == nullptr) return false;
            payload.push_back(this->make<ParameterNode>(
                entry_begin, std::move(label), std::move(type)));
            return true;
        };

        if (this->accept(ZTokenKind::LBrace)) {
            payload_kind = PayloadKind::Fields;
            if (!this->parse_list(ZTokenKind::RBrace, {false, true},
                                  "Expected ',' or '}' after the field.",
                                  parse_entry)) {
                return nullptr;
            }
        } else if (this->accept(ZTokenKind::LParen)) {
            payload_kind = PayloadKind::Positional;
            if (!this->parse_list(ZTokenKind::RParen, {false, true},
                                  "Expected ',' or ')' after the payload type.",
                                  parse_entry)) {
                return nullptr;
            }
        }

        ZExpression tag;
        if (this->accept(ZTokenKind::Equal)) {
            tag = this->parse_expression();
            if (tag == nullptr) return nullptr;
        }

        return this->make<ZAnnotations::VariantCaseNode<ZOffsetType>>(
            begin, std::move(name), payload_kind, std::move(payload),
            std::move(tag));
    }
}  // namespace Z::Zaban::Langs::ZLang
