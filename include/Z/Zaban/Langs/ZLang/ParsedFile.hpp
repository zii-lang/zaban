#pragma once

#include <Z/Zaban/AST/Node.hpp>
#include <Z/Zaban/Langs/ZLang/Parser.hpp>
#include <Z/Zaban/Langs/ZLang/Preprocessor.hpp>
#include <Z/Zaban/Lex/LexerDiagnostic.hpp>
#include <Z/Zaban/SourcePosition.hpp>
#include <Z/Zirsakht/Source/SourceBuffer.hpp>
#include <Z/Zirsakht/Source/SourceId.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Z::Zaban::Langs::ZLang {
    enum class FileKind {
        /// A `.z` file.
        Source,
        /// A `.zi` signature file.
        Signature,
    };

    /// A problem that the lexer, the preprocessor or the parser found.
    struct SyntaxDiagnostic {
        enum class Stage { Lexer, Preprocessor, Parser };

        Stage                        stage;
        Lex::LexerDiagnosticSeverity severity;
        OffsetRange<ZOffsetType>     range;
        std::string                  message;
    };

    /// One file's syntax tree, together with the source it came from.
    struct ParsedFile {
        Zirsakht::Source::SourceId                            source;
        std::shared_ptr<const Zirsakht::Source::SourceBuffer> text;
        FileKind                                              kind;
        /// Only the statements that parsed. A statement with a syntax error
        /// is missing.
        ZModule module;
        /// In the order of their place in the source.
        std::vector<SyntaxDiagnostic> diagnostics;

        /** @brief The source text of a node of this file. This is how to get
         * the name of an identifier, or the spelling of a literal.
         *
         * Valid for as long as `text` is alive. */
        [[nodiscard]]
        std::string_view text_of(const AST::Node<ZOffsetType>& node) const;

        [[nodiscard]]
        bool has_errors() const noexcept;
    };

    /** @brief Runs the lexer, the preprocessor and the parser on one file.
     *
     * All three run even when an earlier one reports errors, so there is a tree
     * for the parts of the file that are correct.
     *
     * @param text The contents of the file. Must not be null.
     * @param config The values that `#if` conditions can test.
     */
    [[nodiscard]]
    ParsedFile parse_file(
        Zirsakht::Source::SourceId                            source,
        std::shared_ptr<const Zirsakht::Source::SourceBuffer> text,
        FileKind kind, ZConfigSource& config);
}  // namespace Z::Zaban::Langs::ZLang
