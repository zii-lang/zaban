#pragma once

#include <Z/Zaban/AST/Annotation.hpp>
#include <Z/Zaban/AST/Atomic.hpp>
#include <Z/Zaban/AST/Condition.hpp>
#include <Z/Zaban/AST/Declaration.hpp>
#include <Z/Zaban/AST/Expression.hpp>
#include <Z/Zaban/AST/Module.hpp>
#include <Z/Zaban/AST/Parameter.hpp>
#include <Z/Zaban/AST/Statement.hpp>
#include <Z/Zaban/Langs/ZLang/Lexer.hpp>
#include <Z/Zaban/Langs/ZLang/ParserDiagnostic.hpp>
#include <Z/Zaban/Langs/ZLang/TokenKind.hpp>
#include <Z/Zaban/Parse/Parser.hpp>
#include <Z/Zaban/Parse/TokenStream.hpp>
#include <concepts>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

// Extensions
#include <Z/Zaban/Langs/ZLang/AST/Annotations/VariantAnnotation.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Condition.hpp>
#include <Z/Zaban/Langs/ZLang/AST/ElseClause.hpp>
#include <Z/Zaban/Langs/ZLang/AST/GenericParameter.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Item.hpp>
#include <Z/Zaban/Langs/ZLang/AST/Pattern.hpp>
#include <Z/Zaban/Langs/ZLang/AST/WhenClause.hpp>

namespace Z::Zaban::Langs::ZLang {
    using ZOffsetType  = std::size_t;
    using ZTokenKind   = ZLang::TokenKind;
    using ZTokenType   = Lex::Token<ZTokenKind, ZOffsetType>;
    using ZTokenTypeP  = std::shared_ptr<ZTokenType>;
    using ZTokenStream = Parse::TokenStream<ZTokenKind, ZOffsetType>;

    using ZAtomic      = AST::Atomic<ZOffsetType>;
    using ZParameter   = AST::Parameter<ZOffsetType>;
    using ZExpression  = AST::Expression<ZOffsetType>;
    using ZAnnotation  = AST::Annotation<ZOffsetType>;
    using ZStatement   = AST::Statement<ZOffsetType>;
    using ZDeclaration = AST::Declaration<ZOffsetType>;
    using ZModule      = AST::Module<ZOffsetType>;
    using ZCondition   = AST::ZLang::Condition<ZOffsetType>;
    using ZPattern     = AST::ZLang::Pattern<ZOffsetType>;
    using ZGenerics    = AST::ZLang::GenericParameters<ZOffsetType>;
    using ZItem        = AST::ZLang::Item<ZOffsetType>;

    /** @brief Recursive descent parser for ZLang.
     *
     * The syntax is the grammar page of the design repository
     * (docs/language/grammar.mdx). Every parse_* function follows one rule: it
     * returns nullptr (or nullopt, or false) exactly when it has already
     * reported why, so a caller only passes the failure on. Statement lists
     * catch it, skip to the next statement and go on. A module that comes with
     * diagnostics therefore holds only the statements that parsed.
     */
    class ZParser : public Parse::Parser<ZTokenKind, ZOffsetType> {
       public:
        /// Constructs nested deeper than this are rejected, because the parser
        /// recurses and hostile input would overflow the stack.
        static constexpr std::size_t MAX_NESTING = 512;

       private:
        // ─────────────────────────────────────────────
        // State
        // ─────────────────────────────────────────────

        /// How many braces and `if`/`loop` sentinels are open.
        struct OpenCounts {
            std::ptrdiff_t braces    = 0;
            std::ptrdiff_t sentinels = 0;
        };

        ZTokenStream             m_stream;
        ZParserDiagnosticContext m_diagnostics;
        /// End offset of the last consumed token. Where the current node ends.
        ZOffsetType m_last_end = 0;
        std::size_t m_nesting  = 0;
        OpenCounts  m_open;
        /// Set once nesting was too deep. The rest of the input is dropped.
        bool m_aborted = false;
        /// Set while parsing a `.zi` file, which has fewer kinds of items.
        bool m_is_signature = false;

        /// Counts one level of recursion for as long as it lives.
        class NestingScope {
           private:
            ZParser& m_parser;
            bool     m_ok;

           public:
            explicit NestingScope(ZParser& parser);
            ~NestingScope();
            NestingScope(const NestingScope&)            = delete;
            NestingScope& operator=(const NestingScope&) = delete;

            explicit operator bool() const {
                return this->m_ok;
            }
        };

        // ─────────────────────────────────────────────
        // Cursor
        // ─────────────────────────────────────────────

        /// Kind of the token n positions ahead. Eof past the end.
        ZTokenKind               kind(std::size_t n = 0) const;
        OffsetRange<ZOffsetType> here() const;
        bool                     at_end() const;
        bool                     at(ZTokenKind expected) const;
        void                     take();
        bool                     accept(ZTokenKind expected);
        bool expect(ZTokenKind expected, std::string_view reason);

        /// Whether the current token is `first`, or a longer token that spells
        /// `first` at its start, like `>>=` for `>`.
        bool starts_with(ZTokenKind first) const;
        /// Consumes only `first` from such a token. What is left of it stays
        /// the current token, joined with the next one where the two spell an
        /// operator: after the `?` of `x?&&y`, the current token is `&&`.
        bool accept_first(ZTokenKind first);

        // ─────────────────────────────────────────────
        // Errors and recovery
        // ─────────────────────────────────────────────

        /// Reports an error at the current token. Returns nullptr so that a
        /// parse function can return the call.
        std::nullptr_t fail(ZParserDiagnosticKind kind,
                            std::string_view      reason);
        void synchronize(const OpenCounts& base, ZOffsetType consumed_end,
                         bool in_block);
        bool is_recovery_point(const OpenCounts& base) const;

        // ─────────────────────────────────────────────
        // Helpers
        // ─────────────────────────────────────────────

        /// Builds a node that spans from `begin` to the last consumed token.
        template<typename T, typename... Args>
        std::shared_ptr<T> make(ZOffsetType begin, Args&&... args) const {
            auto node = std::make_shared<T>(std::forward<Args>(args)...);
            node->set_location(
                OffsetRange<ZOffsetType>(begin, this->m_last_end));
            return node;
        }

        struct ListShape {
            bool allow_empty;
            bool allow_trailing_comma;
        };

        /// Parses comma-separated elements and the closing token. The opening
        /// token is already consumed. `element` returns false on failure.
        /// `trailing_comma` is set when the last element had a comma.
        template<std::invocable F>
        bool parse_list(ZTokenKind close, ListShape shape,
                        std::string_view close_reason, F element,
                        bool* trailing_comma = nullptr) {
            if (this->starts_with(close)) {
                if (!shape.allow_empty) {
                    this->fail(ZParserDiagnosticKind::ErrorEmptyList,
                               "This list needs at least one element.");
                    return false;
                }
                return this->accept_first(close);
            }

            while (true) {
                if (!element()) return false;

                const bool comma = this->accept(ZTokenKind::Comma);
                if (this->starts_with(close) &&
                    (!comma || shape.allow_trailing_comma)) {
                    if (trailing_comma != nullptr) *trailing_comma = comma;
                    return this->accept_first(close);
                }
                if (!comma) {
                    this->fail(ZParserDiagnosticKind::ErrorExpectedToken,
                               close_reason);
                    return false;
                }
            }
        }

        /// What a function expression, a trait item, an enforce item and a
        /// signature share.
        struct FunctionHead {
            ZGenerics               generics;
            std::vector<ZParameter> params;
            ZAnnotation             return_type;
        };

        enum class GenericsMode { Allowed, Forbidden };
        std::optional<FunctionHead> parse_function_head(GenericsMode mode);

        // ─────────────────────────────────────────────
        // Productions
        // ─────────────────────────────────────────────

        ZAtomic parse_literal_atomic();
        ZAtomic parse_array_literal(bool* trailing_comma = nullptr);
        ZAtomic parse_identifier_atomic(std::string_view reason);
        /// IDENTIFIER ( "::" IDENTIFIER )*, after the first segment.
        std::optional<std::vector<ZAtomic>> parse_path_tail(ZAtomic first);

        ZParameter                              parse_param();
        std::optional<std::vector<ZParameter>>  parse_param_list();
        std::optional<ZGenerics>                parse_generic_params();
        std::optional<ZGenerics>                parse_optional_generic_params();
        std::optional<std::vector<ZAnnotation>> parse_generic_args();
        std::optional<std::vector<ZAnnotation>> parse_bound_list();

        // A `seed` is an operand that is already parsed. The expression then
        // continues after it instead of starting at the current token.
        ZExpression parse_expression(ZExpression seed = nullptr);
        ZExpression parse_coalesce(ZExpression seed);
        ZExpression parse_binary(int min_precedence, ZExpression seed);
        ZExpression parse_comparison_operand();
        ZExpression parse_prefix();
        ZExpression parse_postfix(ZExpression seed);
        ZExpression parse_primary();
        ZExpression parse_function();
        ZExpression parse_struct_literal(ZExpression type);

        ZExpression parse_conditional();
        std::optional<AST::ZLang::ElseClause<ZOffsetType>>
                                            parse_optional_else();
        AST::ZLang::WhenClause<ZOffsetType> parse_when_clause();

        // `after_paren` tells a condition that it directly follows a `(`,
        // the one place where it may start with an array literal.
        ZCondition parse_condition(bool after_paren = false);
        ZCondition parse_and_condition(bool after_paren);
        ZCondition parse_primary_condition(bool after_paren);
        ZCondition parse_grouped_condition();
        ZCondition parse_function_condition(bool after_paren);
        ZCondition parse_expression_condition(ZExpression seed = nullptr);
        std::optional<AST::ZLang::ConditionComparison<ZOffsetType>>
        parse_condition_comparison();

        ZPattern parse_pattern();
        ZPattern parse_name_pattern();

        enum class DeclarationMode {
            /// A `.z` file.
            Source,
            /// A `.zi` signature file, where types can be abstract and enforce
            /// blocks list no methods.
            Signature,
        };

        ZDeclaration parse_declaration();
        ZDeclaration parse_let_declaration();
        ZDeclaration parse_type_declaration(DeclarationMode mode);
        ZDeclaration parse_trait_declaration();
        ZDeclaration parse_enforce_declaration(DeclarationMode mode);
        ZDeclaration parse_use_declaration();
        ZDeclaration parse_signature_item();
        ZDeclaration parse_signature_function();
        ZItem        parse_trait_item();
        ZItem        parse_enforce_item(DeclarationMode mode);
        /// Parses `( item ";" )* "}"` after the opening brace.
        template<std::invocable F>
        std::optional<std::vector<ZItem>> parse_items(F parse_item);

        ZAnnotation parse_type_body(DeclarationMode mode);
        ZAnnotation parse_annotation();
        ZAnnotation parse_pointer_annotation();
        ZAnnotation parse_array_annotation();
        ZAnnotation parse_atom_annotation();
        ZAnnotation parse_named_annotation();
        ZAnnotation parse_struct_annotation(DeclarationMode mode);
        ZAnnotation parse_enum_annotation(DeclarationMode mode);
        ZAnnotation parse_variant_annotation(DeclarationMode mode);
        AST::ZLang::Annotations::VariantCase<ZOffsetType> parse_variant_case();

        ZStatement parse_statement();
        ZStatement parse_block_statement();
        ZStatement parse_label_statement();
        ZStatement parse_jump_statement();
        ZStatement parse_goto_statement();
        ZStatement parse_return_statement();
        ZStatement parse_declaration_statement(ZDeclaration declaration);

       public:
        explicit ZParser(ZTokenStream stream);

        /** @brief Parses a `.z` module file. */
        ZModule parse() override;

        /** @brief Parses a `.zi` signature file. */
        ZModule parse_signature();

        ZTokenStream get_stream() const {
            return this->m_stream;
        }

        const ZParserDiagnosticContext& diagnostics() const {
            return this->m_diagnostics;
        }

        static ZModule parse(ZTokenStream stream) {
            ZParser parser(std::move(stream));
            return parser.parse();
        }
    };
}  // namespace Z::Zaban::Langs::ZLang
