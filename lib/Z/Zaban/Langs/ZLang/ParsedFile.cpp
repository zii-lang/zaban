#include <Z/Zaban/Langs/ZLang/ParsedFile.hpp>
#include <algorithm>
#include <utility>

namespace Z::Zaban::Langs::ZLang {
    using Severity = Lex::LexerDiagnosticSeverity;
    using Stage    = SyntaxDiagnostic::Stage;

    static std::string preprocessor_message(const ZPPDiagnostic& diagnostic) {
        switch (diagnostic.code) {
            case ZPpErrorFlags::UnknownDirective:
                return "Unknown directive '#" + diagnostic.arg + "'.";
            case ZPpErrorFlags::UnterminatedIf:
                return "This '#if' has no '#end'.";
            case ZPpErrorFlags::UnmatchedElif:
                return "'#elif' without an '#if'.";
            case ZPpErrorFlags::UnmatchedElse:
                return "'#else' without an '#if'.";
            case ZPpErrorFlags::UnmatchedEnd:
                return "'#end' without an '#if'.";
            case ZPpErrorFlags::ElseAfterElse:
                return "This branch comes after '#else'.";
            case ZPpErrorFlags::MalformedCondition:
                return "This condition is malformed.";
            case ZPpErrorFlags::UnKnownConfigKey:
                return "Unknown configuration name '" + diagnostic.arg + "'.";
            case ZPpErrorFlags::None:
                break;
        }
        return "Invalid directive.";
    }

    /// Whether the lexer already reported an error in this range. The parser
    /// then stumbles over the same characters, which is not a second mistake.
    static bool is_lexer_error(const std::vector<SyntaxDiagnostic>& diagnostics,
                               const OffsetRange<ZOffsetType>&      range) {
        return std::ranges::any_of(diagnostics, [&](const auto& diagnostic) {
            return diagnostic.stage == Stage::Lexer &&
                   diagnostic.severity == Severity::Error &&
                   diagnostic.range.begin < range.end &&
                   range.begin < diagnostic.range.end;
        });
    }

    std::string_view ParsedFile::text_of(
        const AST::Node<ZOffsetType>& node) const {
        const auto range = node.location();
        return this->text->text().substr(range.begin, length(range));
    }

    bool ParsedFile::has_errors() const noexcept {
        return std::ranges::any_of(
            this->diagnostics, [](const auto& diagnostic) {
                return diagnostic.severity == Severity::Error;
            });
    }

    ParsedFile parse_file(
        Zirsakht::Source::SourceId                            source,
        std::shared_ptr<const Zirsakht::Source::SourceBuffer> text,
        FileKind kind, ZConfigSource& config) {
        std::vector<SyntaxDiagnostic> diagnostics;
        std::string_view              contents = text->text();

        ZLexer     lexer(contents);
        auto       tokens = lexer.finalize();
        const auto lexer_diagnostics =
            lexer.diagnostics().cast<ZLexerDiagnosticContext>();
        for (const auto& diagnostic: lexer_diagnostics->all()) {
            diagnostics.push_back({Stage::Lexer, diagnostic.severity(),
                                   diagnostic.range(),
                                   std::string(diagnostic.reason())});
        }

        ZPreprocessor preprocessor(contents);
        preprocessor.set_config_source(config);
        tokens = preprocessor.process(std::move(tokens));
        for (const auto& diagnostic: preprocessor.diagnostics()) {
            diagnostics.push_back({Stage::Preprocessor, diagnostic.severity,
                                   diagnostic.range,
                                   preprocessor_message(diagnostic)});
        }

        ZParser parser{ZTokenStream(std::move(tokens))};
        auto    module = kind == FileKind::Signature ? parser.parse_signature()
                                                     : parser.parse();
        for (const auto& diagnostic: parser.diagnostics().all()) {
            if (is_lexer_error(diagnostics, diagnostic.range())) continue;
            diagnostics.push_back({Stage::Parser, diagnostic.severity(),
                                   diagnostic.range(),
                                   std::string(diagnostic.reason())});
        }

        std::ranges::stable_sort(diagnostics, {}, [](const auto& diagnostic) {
            return diagnostic.range.begin;
        });

        return {source, std::move(text), kind, std::move(module),
                std::move(diagnostics)};
    }
}  // namespace Z::Zaban::Langs::ZLang
