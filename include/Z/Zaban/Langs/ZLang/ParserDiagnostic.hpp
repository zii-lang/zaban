#pragma once

#include <Z/Zaban/Lex/LexerDiagnostic.hpp>
#include <Z/Zaban/SourcePosition.hpp>
#include <cstdint>
#include <string_view>
#include <vector>

namespace Z::Zaban::Langs::ZLang {
    /// Every parser diagnostic is an error today.
    enum class ZParserDiagnosticKind : std::uint32_t {
        ErrorUnexpectedEndOfFile,
        ErrorExpectedToken,
        ErrorExpectedIdentifier,
        ErrorExpectedType,
        ErrorExpectedExpression,
        ErrorExpectedPattern,
        ErrorExpectedDeclaration,
        /// A list that needs at least one element is empty.
        ErrorEmptyList,
        /// `a < b < c`: comparisons do not chain.
        ErrorChainedComparison,
        /// `struct`, `enum` or `vari` outside the right side of `type N =`.
        ErrorAnonymousType,
        /// `T[]`: an array type without a size.
        ErrorMissingArraySize,
        /// `func(a = 1)`: parameters have no default values.
        ErrorDefaultParameter,
        /// Type parameters on something that cannot have them.
        ErrorUnexpectedGenerics,
        /// `trait Add<T : Copy>`: trait parameters have no bounds.
        ErrorTraitParameterBound,
        /// `pub` before an enforce or a use.
        ErrorPubNotAllowed,
        /// A full-form `if` or `loop` without a `when` clause.
        ErrorMissingWhen,
        /// A condition that starts with an unparenthesized array literal.
        ErrorArrayInCondition,
        /// A token that no production uses yet, such as `@`.
        ErrorReservedToken,
        ErrorNestingTooDeep,
    };

    class ZParserDiagnostic : public Lex::LexerDiagnostic<> {
       private:
        ZParserDiagnosticKind _kind;
        std::string_view      _reason;

       public:
        /** @brief Creates an error. `reason` has to be a string literal. */
        ZParserDiagnostic(ZParserDiagnosticKind kind, std::string_view reason,
                          OffsetRange<> range) :
            Lex::LexerDiagnostic<>(range, Lex::LexerDiagnosticSeverity::Error),
            _kind(kind), _reason(reason) {
        }

        ZParserDiagnosticKind kind() const {
            return this->_kind;
        }

        std::string_view reason() const {
            return this->_reason;
        }
    };

    class ZParserDiagnosticContext {
       private:
        std::vector<ZParserDiagnostic> _diag_vector = {};

       public:
        void add(ZParserDiagnostic diagnostic) {
            this->_diag_vector.push_back(std::move(diagnostic));
        }

        bool has_errors() const noexcept {
            return !this->_diag_vector.empty();
        }

        const std::vector<ZParserDiagnostic>& all() const {
            return this->_diag_vector;
        }
    };
}  // namespace Z::Zaban::Langs::ZLang
