// System imports
// Z imports
#include <Z/Zaban/Langs/ZLang/Lexer.hpp>
#include <Z/Zaban/Lex/ScanUtil.hpp>
#include <Z/Zirsakht/Log/DefaultLogger.hpp>

#include "Z/Zaban/BitmaskEnum.hpp"
#include "Z/Zaban/Langs/ZLang/LexerDiagnostic.hpp"
#include "Z/Zaban/Langs/ZLang/ScanResult.hpp"

namespace Z::Zaban::Langs::ZLang {
    static bool scan_whitespace_or_newline(ZLexer& lexer) {
        const auto* p0 = lexer.peek();

        if (p0 == nullptr) {
            return false;
        }

        if (Lex::CharUtil::is_whitespace(*p0)) {
            lexer.mark_pending(TokenFlags::WhiteSpaceBefore);
            lexer.advance();
            return true;
        }

        if (!Lex::CharUtil::is_linefeed(*p0)) {
            return false;
        }
        lexer.mark_pending(TokenFlags::AtLineStart |
                           TokenFlags::WhiteSpaceBefore);
        const auto* p1 = lexer.peek(1);

        if (p1 == nullptr) {
            lexer.advance();
            return true;
        }

        ZLexerPositionType line_char_count = 0;

        if (Lex::ScanUtil::is_newline_seq(*p0, *p1, &line_char_count)) {
            lexer.advance(line_char_count);

        } else {
            lexer.advance();
        }

        return true;
    }

    static ZLexerSkipResult scan_line_comment(ZLexer& lexer) {
        lexer.set_state(ZLexerInternalState::LineComment);

        while (const auto* p0 = lexer.peek()) {
            if (Lex::CharUtil::is_linefeed(*p0)) {
                lexer.set_state(ZLexerInternalState::Normal);

                // dont consume the newline here.
                return ZLexerSkipResult::Consumed;
            }

            lexer.advance();
        }

        // EOF terminates a line comment successfully.
        lexer.set_state(ZLexerInternalState::Normal);
        lexer.quote_progress().in_line_comment = true;

        return ZLexerSkipResult::EndOfInput;
    }

    static ZLexerSkipResult scan_block_comment(ZLexer&            lexer,
                                               ZLexerPositionType start) {
        lexer.set_state(ZLexerInternalState::BlockComment);
        // an unterminated comment is only diagnosed in finalize(). by then the
        // '*/' is no longer reachable from the cursor
        lexer.mark_token_start(start);
        lexer.quote_progress() = {};

        while (true) {
            const auto* p0 = lexer.peek();

            if (p0 == nullptr) {
                return ZLexerSkipResult::Incomplete;
            }

            const auto* p1 = lexer.peek(1);

            if (p1 == nullptr) {
                lexer.quote_progress().after_star = *p0 == '*';
            }

            if (p1 != nullptr && *p0 == '*' && *p1 == '/') {
                lexer.advance(2);

                lexer.set_state(ZLexerInternalState::Normal);

                return ZLexerSkipResult::Consumed;
            }

            lexer.advance();
        }
    }

    static ZLexerSkipResult scan_comment(ZLexer& lexer) {
        const auto* p0 = lexer.peek();

        if (p0 == nullptr) {
            return ZLexerSkipResult::EndOfInput;
        }

        const auto* p1 = lexer.peek(1);

        if (p1 == nullptr ||
            !Lex::ScanUtil::is_either_slash_comment(*p0, *p1)) {
            return ZLexerSkipResult::NonTrivial;
        }

        const bool is_line_comment =
            Lex::ScanUtil::is_double_slash_comment(*p0, *p1);

        const auto start = lexer.get_offset();
        // Consume // or /*
        lexer.advance(2);

        if (is_line_comment) {
            return scan_line_comment(lexer);
        }

        return scan_block_comment(lexer, start);
    }

    ZLexerSkipResult ZLexer::skip_trivial() {
        //
        // Resume an incomplete trivia construct.
        //
        switch (this->_state) {
            case ZLexerInternalState::LineComment: {
                const auto result = scan_line_comment(*this);

                if (result == ZLexerSkipResult::Incomplete ||
                    result == ZLexerSkipResult::EndOfInput) {
                    return result;
                }

                break;
            }

            case ZLexerInternalState::BlockComment: {
                const auto result =
                    scan_block_comment(*this, this->_token_start);

                if (result != ZLexerSkipResult::Consumed) {
                    return result;
                }

                break;
            }

            default:
                break;
        }

        //
        // Normal trivia scanning.
        //
        while (true) {
            if (this->peek() == nullptr) {
                return ZLexerSkipResult::EndOfInput;
            }

            if (scan_whitespace_or_newline(*this)) {
                continue;
            }

            const auto comment_result = scan_comment(*this);

            switch (comment_result) {
                case ZLexerSkipResult::NonTrivial:
                    return ZLexerSkipResult::NonTrivial;

                case ZLexerSkipResult::Incomplete:
                    return ZLexerSkipResult::Incomplete;

                case ZLexerSkipResult::EndOfInput:
                    return ZLexerSkipResult::EndOfInput;

                case ZLexerSkipResult::Consumed:
                    // WARNING: Whatever follows the comment may be more trivia
                    // bs.
                    break;
            }
        }
    }

    ScanResult ZLexer::scan_impl() {
        if (this->eob()) {
            return ScanResult::EndOfInput;
        }
        this->_dc.record_scan();

#if ZABAN_DEBUG_MODE
        Zirsakht::Log::DefaultLogger::set_default_log_level(
            Zirsakht::Log::Level::Debug);
        Zirsakht::Log::DefaultLogger::out(
            Zirsakht::Log::Level::Debug,
            "Scan recorded for lexer {} with total of {}.\n", this->get_ptr(),
            this->diagnostics().scan_count());
#endif

        // A malformed token is reported and consumed whole, so the scan goes on
        // and only the final result tells the caller about it.
        bool malformed = false;

        if (this->_state != ZLexerInternalState::Normal) {
            // Resuming a token the previous buffer left open. continue from
            // where it started not from the start of this buffer
            ScanResult fix_result = this->scan_fix(this->_token_start);
            if (ScanResult::Error == fix_result) {
                malformed = true;
            } else if (ScanResult::Scanned != fix_result) {
                return fix_result;
            }
        }

        while (!this->eob()) {
            const auto skip_result = this->skip_trivial();

            switch (skip_result) {
                case ZLexerSkipResult::Incomplete:
                    return ScanResult::Incomplete;
                case ZLexerSkipResult::EndOfInput:
                    return malformed ? ScanResult::Error
                                     : ScanResult::EndOfInput;
                case ZLexerSkipResult::NonTrivial:
                    break;
                default:
                    return ScanResult::Error;
            }

            const auto* p = this->peek();
            if (nullptr == p) ZABAN_UNLIKELY {
                    return ScanResult::EndOfInput;
                }

            const auto start = this->get_offset();
            const auto p0    = *p;
            const auto p1    = this->peek(1) != nullptr ? *this->peek(1) : 0;

            if (p0 == '\'' || p0 == '"') {
                if (p0 == '\'') {
                    this->set_state(ZLexerInternalState::SQString);
                } else {
                    this->set_state(ZLexerInternalState::DQString);
                }
                this->_quote_progress = {};
                this->advance();
                ScanResult fix_result = this->scan_fix(start);
                if (ScanResult::Scanned != fix_result) {
                    return fix_result;
                }
                continue;
            }

            if (Zaban::Lex::CharUtil::is_digit(p0)) {
                if ('0' == p0) {
                    this->set_state(ZLexerInternalState::ZeroStart);
                } else {
                    this->set_state(ZLexerInternalState::Number);
                }
                this->advance();
                ScanResult fix_result = this->scan_fix(start);
                if (ScanResult::Error == fix_result) {
                    malformed = true;
                } else if (ScanResult::Scanned != fix_result) {
                    return fix_result;
                }

                continue;
            }

            if (is_identifier_start(p0)) {
                this->set_state(ZLexerInternalState::Identifier);

                ScanResult fix_result = this->scan_fix(start);
                if (ScanResult::Error == fix_result) {
                    malformed = true;
                } else if (ScanResult::Scanned != fix_result) {
                    return fix_result;
                }

                continue;
            }

            // A leading-dot floating point literal, e.g. .10.
            if (p0 == '.' && p1 != 0 && Zaban::Lex::CharUtil::is_digit(p1)) {
                this->advance();
                this->set_state(ZLexerInternalState::FloatNumber);

                ScanResult fix_result = this->scan_fix(start);
                if (ScanResult::Error == fix_result) {
                    malformed = true;
                } else if (ScanResult::Scanned != fix_result) {
                    return fix_result;
                }

                continue;
            }

            const auto kind = [p0]() -> std::optional<ZLexerTokenKind> {
                switch (p0) {
                    case '(':
                        return ZLexerTokenKind::LParen;
                    case ')':
                        return ZLexerTokenKind::RParen;
                    case '[':
                        return ZLexerTokenKind::LBrak;
                    case ']':
                        return ZLexerTokenKind::RBrak;
                    case '{':
                        return ZLexerTokenKind::LBrace;
                    case '}':
                        return ZLexerTokenKind::RBrace;
                    case ',':
                        return ZLexerTokenKind::Comma;
                    case ':':
                        return ZLexerTokenKind::Colon;
                    case ';':
                        return ZLexerTokenKind::Semicolon;
                    case '^':
                        return ZLexerTokenKind::Caret;
                    case '~':
                        return ZLexerTokenKind::Tilde;
                    case '.':
                        return ZLexerTokenKind::Dot;
                    case '+':
                        return ZLexerTokenKind::Plus;
                    case '-':
                        return ZLexerTokenKind::Minus;
                    case '*':
                        return ZLexerTokenKind::Asterisk;
                    case '/':
                        return ZLexerTokenKind::Slash;
                    case '%':
                        return ZLexerTokenKind::Percent;
                    case '&':
                        return ZLexerTokenKind::Amp;
                    case '|':
                        return ZLexerTokenKind::Pipe;
                    case '=':
                        return ZLexerTokenKind::Equal;
                    case '!':
                        return ZLexerTokenKind::Exclam;
                    case '?':
                        return ZLexerTokenKind::Qmark;
                    case '<':
                        return ZLexerTokenKind::Lesser;
                    case '>':
                        return ZLexerTokenKind::Greater;
                    case '@':
                        return ZLexerTokenKind::AtSign;
                    case '#':
                        return ZLexerTokenKind::Hash;
                    default:
                        return std::nullopt;
                }
            }();

            if (kind.has_value()) {
                add_token(*this, *kind, start, start + 1);
            } else {
                // emitting a dummy so the offset remains in the system
                // WARNING: we could avoid adding a token but if we are to use
                // this lexer for lsp pursposes too, we need keep the span!
                add_token(*this, ZLexerTokenKind::Dummy, start, start + 1);
                this->report(ZLexerDiagnosticKind::ErrorInvalidCharacter,
                             {start, start + 1},
                             "Character is not a valid Zlang token");
            }

            this->advance();
        }

        return malformed ? ScanResult::Error : ScanResult::Scanned;
    }

    bool ZLexer::scan() {
        ScanResult res = this->scan_impl();
        // EndOfInput only means the buffer ran out which is a complete scan
        // exactly when nothing was left open. a caller needs to tell
        // Incomplete from Error calls directly
        // clearing the flag here instead of scan_impl fixes the early eob
        // return
        const bool complete =
            (res == ScanResult::Scanned || res == ScanResult::EndOfInput) &&
            (this->_state == ZLexerInternalState::Normal);

        // A malformed token does not stop the scan. Once the buffer is consumed
        // there is nothing left for finalize() to scan again.
        if (complete || (res == ScanResult::Error && this->eob())) {
            this->_flags =
                unset(this->_flags, ZLexerInvalidationFlag::NeedsScan);
        }
        return complete;
    }
};  // namespace Z::Zaban::Langs::ZLang
