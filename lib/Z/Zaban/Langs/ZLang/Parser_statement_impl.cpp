#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Statements/BlockStatement.hpp>
#include <Z/Zaban/AST/Statements/DeclarationStatement.hpp>
#include <Z/Zaban/AST/Statements/ExpressionStatement.hpp>
#include <Z/Zaban/AST/Statements/FlowStatement.hpp>
#include <Z/Zaban/AST/Statements/LabelStatement.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>

namespace Z::Zaban::Langs::ZLang {
    using FlowKind      = AST::Statements::FlowKind;
    using FlowStatement = AST::Statements::FlowStatement<ZOffsetType>;

    ZStatement ZParser::parse_statement() {
        const NestingScope nesting(*this);
        if (!nesting) return nullptr;

        switch (this->kind()) {
            case ZTokenKind::Pub:
            case ZTokenKind::Let:
            case ZTokenKind::Type:
            case ZTokenKind::Trait:
            case ZTokenKind::Enforce:
            case ZTokenKind::Use: {
                auto declaration = this->parse_declaration();
                if (declaration == nullptr) return nullptr;
                return this->parse_declaration_statement(
                    std::move(declaration));
            }
            case ZTokenKind::LBrace:
                return this->parse_block_statement();
            case ZTokenKind::Label:
                return this->parse_label_statement();
            case ZTokenKind::Break:
            case ZTokenKind::Continue:
                return this->parse_jump_statement();
            case ZTokenKind::Goto:
                return this->parse_goto_statement();
            case ZTokenKind::Return:
                return this->parse_return_statement();
            default:
                break;
        }

        const auto begin      = this->here().begin;
        auto       expression = this->parse_expression();
        if (expression == nullptr ||
            !this->expect(ZTokenKind::Semicolon,
                          "Expected ';' after the expression.")) {
            return nullptr;
        }
        return this->make<AST::Statements::ExpressionStatement<ZOffsetType>>(
            begin, std::move(expression));
    }

    /// Consumes the `;` and wraps the declaration.
    ZStatement ZParser::parse_declaration_statement(ZDeclaration declaration) {
        const auto begin = declaration->location().begin;
        if (!this->expect(ZTokenKind::Semicolon,
                          "Expected ';' after the declaration.")) {
            return nullptr;
        }
        return this->make<AST::Statements::DeclarationStatement<ZOffsetType>>(
            begin, std::move(declaration));
    }

    ZStatement ZParser::parse_block_statement() {
        const auto begin = this->here().begin;
        if (!this->expect(ZTokenKind::LBrace, "Expected '{'.")) return nullptr;

        std::vector<ZStatement> statements;
        while (!this->at_end() && !this->at(ZTokenKind::RBrace)) {
            const auto base         = this->m_open;
            const auto consumed_end = this->m_last_end;
            if (auto statement = this->parse_statement()) {
                statements.push_back(std::move(statement));
            } else {
                this->synchronize(base, consumed_end, true);
            }
        }

        if (!this->expect(ZTokenKind::RBrace,
                          "Expected '}' at the end of the block.")) {
            return nullptr;
        }
        return this->make<AST::Statements::BlockStatement<ZOffsetType>>(
            begin, std::move(statements));
    }

    ZStatement ZParser::parse_label_statement() {
        const auto begin = this->here().begin;
        this->take();  // consume 'label'

        auto name = this->parse_identifier_atomic("Expected a label name.");
        if (name == nullptr ||
            !this->expect(ZTokenKind::Colon,
                          "Expected ':' after the label name.")) {
            return nullptr;
        }
        return this->make<AST::Statements::LabelStatement<ZOffsetType>>(
            begin, std::move(name));
    }

    /// `break` and `continue`, with an optional label.
    ZStatement ZParser::parse_jump_statement() {
        const auto begin = this->here().begin;
        const auto flow =
            this->at(ZTokenKind::Break) ? FlowKind::Break : FlowKind::Continue;
        this->take();  // consume 'break' or 'continue'

        ZAtomic label;
        if (this->at(ZTokenKind::Identifier)) {
            label = this->parse_identifier_atomic("Expected a label name.");
        }
        if (!this->expect(ZTokenKind::Semicolon,
                          "Expected a label or ';' after the jump.")) {
            return nullptr;
        }
        return label == nullptr
                   ? this->make<FlowStatement>(begin, flow)
                   : this->make<FlowStatement>(begin, flow, std::move(label));
    }

    ZStatement ZParser::parse_goto_statement() {
        const auto begin = this->here().begin;
        this->take();  // consume 'goto'

        auto label =
            this->parse_identifier_atomic("Expected a label after 'goto'.");
        if (label == nullptr ||
            !this->expect(ZTokenKind::Semicolon,
                          "Expected ';' after the label.")) {
            return nullptr;
        }
        return this->make<FlowStatement>(begin, FlowKind::Goto,
                                         std::move(label));
    }

    ZStatement ZParser::parse_return_statement() {
        const auto begin = this->here().begin;
        this->take();  // consume 'return'

        if (this->accept(ZTokenKind::Semicolon)) {
            return this->make<FlowStatement>(begin, FlowKind::Return);
        }

        auto value = this->parse_expression();
        if (value == nullptr ||
            !this->expect(ZTokenKind::Semicolon,
                          "Expected ';' after the returned value.")) {
            return nullptr;
        }
        return this->make<FlowStatement>(begin, FlowKind::Return,
                                         std::move(value));
    }
}  // namespace Z::Zaban::Langs::ZLang
