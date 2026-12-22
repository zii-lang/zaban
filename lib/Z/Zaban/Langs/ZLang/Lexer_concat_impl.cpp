#include <Z/Zaban/Langs/ZLang/Lexer.hpp>
#include <Z/Zirsakht/Log/DefaultLogger.hpp>
#include <algorithm>
#include <iterator>

// Concatenating two scanned buffers has to give the tokens that one scan of the
// joined text gives. Only the seam can go wrong, in one of three ways:
//
//  1. The left side stopped inside a string or a comment. The right side was
//     scanned as if it were code, so it is scanned again from that state.
//  2. The left side ends with a token that the right side makes longer, like
//     `le` + `t`. That token is taken back and scanned again together with the
//     right side.
//  3. Neither. The tokens are appended. An operator that is cut in two needs no
//     care here, because finalize() joins operators over the whole stream.

namespace Z::Zaban::Langs::ZLang {
    static bool is_inside_literal_or_comment(ZLexerInternalState state) {
        return state == ZLexerInternalState::SQString ||
               state == ZLexerInternalState::DQString ||
               state == ZLexerInternalState::LineComment ||
               state == ZLexerInternalState::BlockComment;
    }

    /// Whether `next` can make the unsettled token `tail` longer.
    static bool can_continue(const std::string& tail, const char next) {
        if (tail.empty()) return false;

        if (tail.front() == '/') return next == '/' || next == '*';
        if (tail == ".") return Lex::CharUtil::is_digit(next);

        return is_identifier_continue(next) ||
               (!is_identifier_start(tail.front()) && next == '.');
    }

    /** The text of the last token, if it touches the end of the input and more
     * input could change it: a word, a number, or a `.` or `/`. Empty
     * otherwise. */
    std::string ZLexer::unsettled_tail() const {
        if (!this->_parts.empty()) return this->_tail;

        const auto end = this->get_end_offset();

        if (this->_state != ZLexerInternalState::Normal) {
            // A number that stopped right after its prefix has no token yet.
            return is_inside_literal_or_comment(this->_state)
                       ? std::string{}
                       : token_text(*this,
                                    ZLexerTokenType(ZLexerTokenKind::Numeric,
                                                    {this->_token_start, end}));
        }

        if (this->_tokens.empty() || this->_tokens.back().range.end != end) {
            return {};
        }

        auto text = token_text(*this, this->_tokens.back());
        if (text.empty() || (text.front() != '/' && text.front() != '.' &&
                             !is_identifier_continue(text.front()))) {
            return {};
        }
        return text;
    }

    /// Case 1: scans `chunk` again from the state that this lexer ended in.
    void ZLexer::rescan_as_continuation(ZLexer& chunk) {
        chunk._tokens.clear();
        chunk._dc.clear_diagnostics();
        chunk._state          = this->_state;
        chunk._token_start    = this->_token_start;
        chunk._quote_progress = this->_quote_progress;
        chunk._pending        = this->_pending;
        chunk._start_offset   = this->_offset;
        chunk._offset         = chunk._start_offset;
        chunk.scan();

        this->_pending = TokenFlags::None;
    }

    /// Case 2: takes the last token back and scans it together with `chunk`.
    void ZLexer::rescan_with_tail(ZLexer& chunk, const std::string& tail) {
        const auto start = this->_offset - tail.size();

        if (this->_state == ZLexerInternalState::Normal) {
            this->_pending =
                static_cast<TokenFlags>(this->_tokens.back().flags);
            this->_tokens.pop_back();
        }
        this->_dc.drop_from(start);

        // The chunk was counted when it was first scanned. Scanning it once
        // more is an implementation detail.
        const bool was_scanned =
            !has(chunk._flags, ZLexerInvalidationFlag::NeedsScan);
        auto counters = chunk._dc;
        counters.clear_diagnostics();

        const std::string joined = tail + std::string(chunk._buffer);
        const auto        buffer = chunk._buffer;

        chunk._tokens.clear();
        chunk._dc.clear_diagnostics();
        chunk._state          = ZLexerInternalState::Normal;
        chunk._quote_progress = {};
        chunk._pending        = this->_pending;
        chunk._buffer         = joined;
        chunk._start_offset   = start;
        chunk._offset         = start;
        chunk.scan();

        if (was_scanned) {
            for (auto& diagnostic: chunk._dc.all()) counters.add(diagnostic);
            chunk._dc = std::move(counters);
        }

        // `joined` ends here, so what depends on its text is settled now.
        chunk._tail         = chunk.unsettled_tail();
        chunk._parts        = {buffer};
        chunk._buffer       = buffer;
        chunk._start_offset = start + tail.size();

        this->_pending = TokenFlags::None;
    }

    /// Appends the tokens of a chunk that fits the state of this lexer.
    void ZLexer::append_scanned(ZLexer& chunk) {
        // Whitespace before the seam belongs to the first token after it.
        if (chunk._tokens.empty()) {
            chunk._pending |= this->_pending;
        } else {
            chunk._tokens.front().flags |= to_underlying(this->_pending);
        }

        const bool is_empty = chunk._offset == this->_offset;
        auto tail = is_empty ? this->unsettled_tail() : chunk.unsettled_tail();

        if (this->_parts.empty()) this->_parts.push_back(this->_buffer);
        if (chunk._parts.empty()) {
            this->_parts.push_back(chunk._buffer);
        } else {
            this->_parts.insert(this->_parts.end(), chunk._parts.begin(),
                                chunk._parts.end());
        }

        this->_tail           = std::move(tail);
        this->_state          = chunk._state;
        this->_token_start    = chunk._token_start;
        this->_quote_progress = chunk._quote_progress;
        this->_pending        = chunk._pending;
        this->_offset         = chunk._offset;

        std::ranges::move(chunk._tokens, std::back_inserter(this->_tokens));
        this->_dc.merge_from(chunk._dc);
        this->_flags |= ZLexerInvalidationFlag::NeedsMerge;
    }

    void ZLexer::append(ZLexer& chunk) {
        // Both sides have to be scanned before their tokens can be joined.
        if (has(this->_flags, ZLexerInvalidationFlag::NeedsScan)) {
            this->scan();
        }

        // The end of the left side closed its line comment too early.
        if (this->_quote_progress.in_line_comment) {
            this->_state = ZLexerInternalState::LineComment;
        }

        auto first_part = chunk._buffer;
        for (const auto part: chunk._parts) {
            first_part = part;
            if (!part.empty()) break;
        }
        const auto tail = this->unsettled_tail();

        const bool continues = is_inside_literal_or_comment(this->_state);
        const bool extends =
            !first_part.empty() && can_continue(tail, first_part.front());
        // `0x` or `1e` is no token yet, whatever follows it.
        const bool unfinished =
            !continues && this->_state != ZLexerInternalState::Normal;

        if (!continues && !extends && !unfinished) {
            if (has(chunk._flags, ZLexerInvalidationFlag::NeedsScan)) {
                chunk.scan();
            }
            this->append_scanned(chunk);
            return;
        }

        if (chunk._parts.size() > 1) {
            // The chunk is itself a concatenation. Its parts are scanned again
            // one by one, because each only depends on what is before it.
            for (auto part: chunk._parts) {
                ZLexer piece(part, this->_offset);
                this->append(piece);
            }
            return;
        }

        if (continues) {
            this->rescan_as_continuation(chunk);
        } else {
            this->rescan_with_tail(chunk, tail);
        }
        this->append_scanned(chunk);
    }

    void ZLexer::concat(const ZLexer& rhs) {
        if (this == &rhs) return;
        ZLexer copy = rhs;
        this->concat(std::move(copy));
    }

    void ZLexer::concat(ZLexer&& rhs) {
        if (this == &rhs) return;

        this->append(rhs);
        this->diagnostics().record_concatenation();

#if ZABAN_DEBUG_MODE
        Zirsakht::Log::DefaultLogger::set_default_log_level(
            Zirsakht::Log::Level::Debug);
        Zirsakht::Log::DefaultLogger::out(Zirsakht::Log::Level::Debug,
                                          "Concat object {} >> {}\n",
                                          rhs.get_ptr(), this->get_ptr());
#endif
    }
}  // namespace Z::Zaban::Langs::ZLang
