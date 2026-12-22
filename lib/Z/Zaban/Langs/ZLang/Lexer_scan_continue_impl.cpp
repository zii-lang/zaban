// System imports
#include <unordered_map>
// Z imports
#include <Z/Zaban/Langs/ZLang/Lexer.hpp>
#include <Z/Zaban/Lex/ScanUtil.hpp>

#include "Z/Zaban/Langs/ZLang/LexerDiagnostic.hpp"

namespace Z::Zaban::Langs::ZLang {
    static ScanResult continue_identifier(ZLexer& lexer) {
        const auto start = lexer.get_offset();

        while (const auto* p = lexer.peek()) {
            if (!is_identifier_continue(*p)) {
                break;
            }

            lexer.advance();
        }

        if (lexer.get_offset() == start) {
            lexer.set_state(ZLexerInternalState::Normal);
            return ScanResult::Scanned;
        }

        const auto text = std::string(lexer.get_buffer().substr(
            start - lexer.get_start_offset(), lexer.get_offset() - start));

        add_token(lexer, classify_identifier(text), start, lexer.get_offset());

        lexer.set_state(ZLexerInternalState::Normal);
        return ScanResult::Scanned;
    }

    static ScanResult continue_line_comment(ZLexer& lexer) {
        const auto start = lexer.get_offset();

        while (const auto* p = lexer.peek()) {
            const auto* next = lexer.peek(1);

            std::size_t newline_count;
            if (Lex::ScanUtil::is_newline_seq(*p, next ? *next : 0,
                                              &newline_count)) {
                lexer.advance(newline_count);
                break;
            }

            lexer.advance();
        }

        if (lexer.get_offset() == start) {
            // Nothing continued the line comment.
            lexer.set_state(ZLexerInternalState::Normal);
            return ScanResult::Scanned;
        }

        lexer.set_state(ZLexerInternalState::Normal);
        return ScanResult::Scanned;
    }

    static ScanResult continue_block_comment(ZLexer& lexer) {
        const auto start = lexer.get_offset();

        while (const auto* p = lexer.peek()) {
            const auto* next = lexer.peek(1);

            if (*p == '*' && next != nullptr && *next == '/') {
                lexer.advance(2);
                lexer.set_state(ZLexerInternalState::Normal);
                return ScanResult::Scanned;
            }

            lexer.advance();
        }

        if (lexer.get_offset() == start) {
            // Nothing continued the block comment.
            lexer.set_state(ZLexerInternalState::Normal);
            return ScanResult::Scanned;
        }

        lexer.set_state(ZLexerInternalState::BlockComment);
        return ScanResult::Incomplete;
    }

    static bool is_valid_escape(const char ch) noexcept {
        switch (ch) {
            case 'n':
            case 'r':
            case 't':
            case '0':
            case '\\':
            case '\'':
            case '"':
                return true;
            default:
                return false;
        }
    }

    static ScanResult continue_string(ZLexer& lexer, ZLexerPositionType start) {
        const bool is_char = lexer.get_state() == ZLexerInternalState::SQString;
        const char quote   = is_char ? '\'' : '"';
        auto&      progress = lexer.quote_progress();

        while (const auto* p = lexer.peek()) {
            if (progress.escaped) {
                if (!is_valid_escape(*p)) {
                    lexer.report(
                        ZLexerDiagnosticKind::ErrorInvalidEscapeSequence,
                        {lexer.get_offset() - 1, lexer.get_offset() + 1},
                        "Escape sequence is not recognized.");
                }

                progress.escaped = false;
                lexer.advance();
                continue;
            }

            if (*p == quote) {
                lexer.advance();
                add_token(
                    lexer,
                    is_char ? ZLexerTokenKind::Char : ZLexerTokenKind::String,
                    start, lexer.get_offset());

                // '' is the empty char. Whether the one character fits a
                // single byte ('é' does not) is a static check.
                if (is_char && progress.characters > 1) {
                    lexer.report(ZLexerDiagnosticKind::ErrorInvalidCharLiteral,
                                 {start, lexer.get_offset()},
                                 "Char literal holds more than one character.");
                }
                lexer.set_state(ZLexerInternalState::Normal);
                return ScanResult::Scanned;
            }

            // UTF-8 continuation bytes belong to the character before them.
            if ((static_cast<unsigned char>(*p) & 0xC0) != 0x80) {
                ++progress.characters;
            }

            progress.escaped = *p == '\\';
            lexer.advance();
        }

        return ScanResult::Incomplete;
    }

    static bool is_digit_of(ZLexerInternalState state, const char ch) {
        switch (state) {
            case ZLexerInternalState::HexNumber:
                return Lex::CharUtil::is_hex_digit(ch);
            case ZLexerInternalState::OctNumber:
                return Lex::CharUtil::is_oct_digit(ch);
            case ZLexerInternalState::BinNumber:
                return Lex::CharUtil::is_bin_digit(ch);
            default:
                return Lex::CharUtil::is_digit(ch);
        }
    }

    /// Consumes the digits of the current state. Returns how many there were.
    static std::size_t skip_digits(ZLexer& lexer) {
        std::size_t count = 0;
        while (const auto* p = lexer.peek()) {
            if (!is_digit_of(lexer.get_state(), *p)) break;
            lexer.advance();
            ++count;
        }
        return count;
    }

    static ScanResult finish_number(ZLexer& lexer, ZLexerPositionType start) {
        add_token(lexer, ZLexerTokenKind::Numeric, start, lexer.get_offset());
        lexer.set_state(ZLexerInternalState::Normal);
        return ScanResult::Scanned;
    }

    /// Swallows the rest of a malformed number, so that '0b102' is one bad
    /// token rather than '0b10' followed by a stray '2'.
    static ScanResult finish_bad_number(ZLexer& lexer, ZLexerPositionType start,
                                        ZLexerDiagnosticKind kind,
                                        std::string_view     reason) {
        while (const auto* p = lexer.peek()) {
            if (!is_identifier_continue(*p)) break;
            lexer.advance();
        }
        lexer.report(kind, {start, lexer.get_offset()}, reason);
        finish_number(lexer, start);
        return ScanResult::Error;
    }

    /// The digits after '0x', '0o', '0b' or an exponent marker. At least one
    /// is required.
    static ScanResult continue_required_digits(ZLexer&            lexer,
                                               ZLexerPositionType start) {
        const auto state = lexer.get_state();

        if (skip_digits(lexer) == 0) {
            if (lexer.eob()) {
                // The next buffer may hold the digits.
                return ScanResult::Incomplete;
            }
            const auto* p = lexer.peek();
            if (is_identifier_continue(*p)) {
                return finish_bad_number(
                    lexer, start, ZLexerDiagnosticKind::ErrorInvalidCharacter,
                    "Invalid digit in number.");
            }
            return finish_bad_number(lexer, start,
                                     incomplete_number_kind(state),
                                     incomplete_number_reason(state));
        }

        const auto* p = lexer.peek();
        if (state != ZLexerInternalState::ScientificNumber && p != nullptr &&
            is_identifier_continue(*p)) {
            return finish_bad_number(
                lexer, start, ZLexerDiagnosticKind::ErrorInvalidCharacter,
                "Invalid digit in number.");
        }
        return finish_number(lexer, start);
    }

    static ScanResult continue_exponent(ZLexer&            lexer,
                                        ZLexerPositionType start) {
        const auto* p = lexer.peek();
        if (p != nullptr && (*p == '+' || *p == '-')) {
            lexer.advance();
        }
        return continue_required_digits(lexer, start);
    }

    static ScanResult continue_number(ZLexer& lexer, ZLexerPositionType start) {
        if (lexer.get_state() == ZLexerInternalState::ZeroStart) {
            const auto* p = lexer.peek();
            const char  c = p != nullptr ? *p : '\0';

            if (c == 'x' || c == 'X') {
                lexer.set_state(ZLexerInternalState::HexNumber);
                lexer.advance();
            } else if (c == 'o' || c == 'O') {
                lexer.set_state(ZLexerInternalState::OctNumber);
                lexer.advance();
            } else if (c == 'b' || c == 'B') {
                lexer.set_state(ZLexerInternalState::BinNumber);
                lexer.advance();
            } else {
                lexer.set_state(ZLexerInternalState::Number);
            }
        }

        switch (lexer.get_state()) {
            case ZLexerInternalState::HexNumber:
            case ZLexerInternalState::OctNumber:
            case ZLexerInternalState::BinNumber:
                return continue_required_digits(lexer, start);
            case ZLexerInternalState::ScientificNumber:
                return continue_exponent(lexer, start);
            default:
                break;
        }

        skip_digits(lexer);

        const auto* p = lexer.peek();
        if (p != nullptr && *p == '.' &&
            lexer.get_state() != ZLexerInternalState::FloatNumber) {
            // The digits after the point are optional: '1.' is a float.
            lexer.set_state(ZLexerInternalState::FloatNumber);
            lexer.advance();
            skip_digits(lexer);
            p = lexer.peek();
        }

        if (p != nullptr && (*p == 'e' || *p == 'E')) {
            lexer.set_state(ZLexerInternalState::ScientificNumber);
            lexer.advance();
            return continue_exponent(lexer, start);
        }

        return finish_number(lexer, start);
    }

    ScanResult ZLexer::scan_fix(ZLexerPositionType start) {
        // if the buffer runs out before it closes the next one can resume from
        // the same start.
        this->_token_start = start;

        switch (this->get_state()) {
            case ZLexerInternalState::LineComment:
                return continue_line_comment(*this);
            case ZLexerInternalState::BlockComment:
                return continue_block_comment(*this);
            case ZLexerInternalState::SQString:
            case ZLexerInternalState::DQString:
                return continue_string(*this, start);
            case ZLexerInternalState::Identifier:
                return continue_identifier(*this);
            case ZLexerInternalState::STATE_NumStart:
            case ZLexerInternalState::ZeroStart:
            case ZLexerInternalState::HexNumber:
            case ZLexerInternalState::OctNumber:
            case ZLexerInternalState::BinNumber:
            case ZLexerInternalState::Number:
            case ZLexerInternalState::FloatNumber:
            case ZLexerInternalState::ScientificNumber:
                return continue_number(*this, start);
            case ZLexerInternalState::Normal:
                return ScanResult::Scanned;
            default:
                return ScanResult::Error;
        }
    }
}  // namespace Z::Zaban::Langs::ZLang
