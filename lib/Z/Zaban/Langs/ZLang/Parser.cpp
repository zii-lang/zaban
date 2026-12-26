#include <Z/Zaban/Langs/ZLang/Parser.hpp>
#include <array>

namespace Z::Zaban::Langs::ZLang {
    /// The scanner marks directive lines and dead `#if` branches instead of
    /// deleting them. The grammar never sees either.
    static ZTokenStream strip_preprocessed(const ZTokenStream& stream) {
        std::vector<ZTokenType> kept;

        while (const auto* token = stream.peek()) {
            if (token->kind == ZTokenKind::Eof) {
                kept.push_back(*token);
                break;
            }

            const auto flags = static_cast<TokenFlags>(token->flags);
            if (token->kind != ZTokenKind::Eob &&
                !has(flags, TokenFlags::DirectiveLine) &&
                !has(flags, TokenFlags::Skipped)) {
                kept.push_back(*token);
            }
            stream.advance();
        }

        return ZTokenStream(std::move(kept));
    }

    ZParser::ZParser(ZTokenStream stream) :
        m_stream(strip_preprocessed(stream)) {
    }

    ZParser::NestingScope::NestingScope(ZParser& parser) :
        m_parser(parser), m_ok(parser.m_nesting < MAX_NESTING) {
        ++parser.m_nesting;
        if (!this->m_ok) {
            parser.fail(ZParserDiagnosticKind::ErrorNestingTooDeep,
                        "This is nested too deeply.");
            // Every enclosing construct fails too. Dropping the input makes
            // them do so at once and without further errors.
            parser.m_aborted = true;
            while (parser.m_stream.advance() != nullptr) {
            }
        }
    }

    ZParser::NestingScope::~NestingScope() {
        --this->m_parser.m_nesting;
    }

    ZTokenKind ZParser::kind(std::size_t n) const {
        const auto* token = this->m_stream.peek(n);
        return token == nullptr ? ZTokenKind::Eof : token->kind;
    }

    OffsetRange<ZOffsetType> ZParser::here() const {
        const auto* token = this->m_stream.peek();
        return token == nullptr ? OffsetRange<ZOffsetType>(this->m_last_end,
                                                           this->m_last_end)
                                : token->range;
    }

    bool ZParser::at_end() const {
        return this->m_stream.end();
    }

    bool ZParser::at(ZTokenKind expected) const {
        return this->kind() == expected;
    }

    void ZParser::take() {
        const auto* token = this->m_stream.advance();
        if (token == nullptr) return;

        this->m_last_end = token->range.end;

        switch (token->kind) {
            case ZTokenKind::LBrace:
                ++this->m_open.braces;
                break;
            case ZTokenKind::RBrace:
                --this->m_open.braces;
                break;
            case ZTokenKind::If:
            case ZTokenKind::Loop:
                ++this->m_open.sentinels;
                break;
            case ZTokenKind::EndIf:
            case ZTokenKind::EndLoop:
                --this->m_open.sentinels;
                break;
            default:
                break;
        }
    }

    bool ZParser::accept(ZTokenKind expected) {
        if (!this->at(expected)) return false;
        this->take();
        return true;
    }

    bool ZParser::expect(ZTokenKind expected, std::string_view reason) {
        if (this->accept(expected)) return true;
        this->fail(ZParserDiagnosticKind::ErrorExpectedToken, reason);
        return false;
    }

    /// A token whose first character is a token of its own.
    struct SplitToken {
        ZTokenKind whole;
        ZTokenKind first;
        ZTokenKind rest;
    };

    static constexpr auto SPLIT_TOKENS = std::to_array<SplitToken>({
        // Closing generic lists.
        {ZTokenKind::GreaterGreater, ZTokenKind::Greater, ZTokenKind::Greater},
        {ZTokenKind::GreaterEqual, ZTokenKind::Greater, ZTokenKind::Equal},
        {ZTokenKind::GreaterGreaterEqual, ZTokenKind::Greater,
         ZTokenKind::GreaterEqual},
        // Postfix `?` before an operator.
        {ZTokenKind::QAmp, ZTokenKind::Qmark, ZTokenKind::Amp},
        {ZTokenKind::QPipe, ZTokenKind::Qmark, ZTokenKind::Pipe},
        {ZTokenKind::QExclam, ZTokenKind::Qmark, ZTokenKind::Exclam},
        // `!!flag` is two prefix operators.
        {ZTokenKind::DExclam, ZTokenKind::Exclam, ZTokenKind::Exclam},
    });

    static const SplitToken* find_split(ZTokenKind whole, ZTokenKind first) {
        for (const auto& split: SPLIT_TOKENS) {
            if (split.whole == whole && split.first == first) return &split;
        }
        return nullptr;
    }

    bool ZParser::starts_with(ZTokenKind first) const {
        return this->at(first) || find_split(this->kind(), first) != nullptr;
    }

    bool ZParser::accept_first(ZTokenKind first) {
        if (this->accept(first)) return true;

        const auto* split = find_split(this->kind(), first);
        if (split == nullptr) return false;

        const auto range = this->here();
        ZTokenType rest(split->rest,
                        OffsetRange<ZOffsetType>(range.begin + 1, range.end));
        this->m_last_end = range.begin + 1;

        // The lexer matched the longest token from the character that is now
        // gone, so the rest has to be matched again.
        while (const auto* next = this->m_stream.peek(1)) {
            if (next->range.begin != rest.range.end) break;

            const auto merged = merge_token_kinds(rest.kind, next->kind);
            if (!merged) break;

            rest = ZTokenType(*merged, OffsetRange<ZOffsetType>(
                                           rest.range.begin, next->range.end));
            this->m_stream.advance();
        }

        this->m_stream.replace_current(rest);
        return true;
    }

    std::nullptr_t ZParser::fail(ZParserDiagnosticKind kind,
                                 std::string_view      reason) {
        if (this->m_aborted) return nullptr;

        if (this->at_end() &&
            kind != ZParserDiagnosticKind::ErrorNestingTooDeep) {
            kind = ZParserDiagnosticKind::ErrorUnexpectedEndOfFile;
        }
        this->m_diagnostics.add(ZParserDiagnostic(kind, reason, this->here()));
        return nullptr;
    }

    /// Whether the current token starts a new statement although the broken one
    /// before it never reached its `;`. The token after it is checked too,
    /// because a misplaced keyword, as in `let type = 1;`, starts nothing.
    bool ZParser::is_recovery_point(const OpenCounts& base) const {
        // Inside braces that the broken statement opened, the same tokens
        // belong to its body: `type` is also a trait item.
        if (this->m_open.braces > base.braces) return false;

        const auto next  = this->kind(1);
        const bool named = next == ZTokenKind::Identifier;

        switch (this->kind()) {
            case ZTokenKind::Pub:
                return next == ZTokenKind::Type || next == ZTokenKind::Trait ||
                       (this->m_is_signature ? named : next == ZTokenKind::Let);
            case ZTokenKind::Enforce:
                return named || next == ZTokenKind::Lesser;
            case ZTokenKind::Use:
                return named;
            case ZTokenKind::Type:
            case ZTokenKind::Trait:
                // A signature file only has these after `pub`.
                return named && !this->m_is_signature;
            case ZTokenKind::Let:
                return (named || next == ZTokenKind::Const) &&
                       !this->m_is_signature;
            default:
                break;
        }

        // A jump is often the whole body of a clause. Resuming at one inside
        // an open `if` would leave its `endif` behind as a second error.
        if (this->m_is_signature || this->m_open.sentinels > base.sentinels) {
            return false;
        }

        switch (this->kind()) {
            case ZTokenKind::Label:
            case ZTokenKind::Goto:
                return named;
            case ZTokenKind::Break:
            case ZTokenKind::Continue:
                return named || next == ZTokenKind::Semicolon;
            case ZTokenKind::Return:
                return next != ZTokenKind::Equal && next != ZTokenKind::Colon;
            default:
                return false;
        }
    }

    /// Skips the rest of a broken statement. `base` is what was open when the
    /// statement started, so a `;` inside a body it opened does not end it.
    /// `consumed_end` is where the token before the statement ended.
    void ZParser::synchronize(const OpenCounts& base, ZOffsetType consumed_end,
                              bool in_block) {
        while (!this->at_end()) {
            if (this->at(ZTokenKind::RBrace) &&
                this->m_open.braces <= base.braces) {
                // It closes the enclosing block. A module has none, so there
                // it is a stray brace.
                if (!in_block) {
                    this->take();
                    this->accept(ZTokenKind::Semicolon);
                }
                break;
            }

            // Resuming at the token that the statement itself failed on would
            // never get past it.
            if (this->m_last_end != consumed_end &&
                this->is_recovery_point(base)) {
                break;
            }

            const bool ends = this->at(ZTokenKind::Semicolon) &&
                              this->m_open.braces <= base.braces &&
                              this->m_open.sentinels <= base.sentinels;
            this->take();
            if (ends) break;
        }

        this->m_open = base;
    }

    ZModule ZParser::parse() {
        ZModule module{};

        while (!this->at_end()) {
            const auto base         = this->m_open;
            const auto consumed_end = this->m_last_end;
            if (auto statement = this->parse_statement()) {
                module.emplace_back(std::move(statement));
            } else {
                this->synchronize(base, consumed_end, false);
            }
        }

        return module;
    }

    ZModule ZParser::parse_signature() {
        this->m_is_signature = true;
        ZModule module{};

        while (!this->at_end()) {
            const auto base         = this->m_open;
            const auto consumed_end = this->m_last_end;
            auto       item         = this->parse_signature_item();
            auto statement = item == nullptr
                                 ? nullptr
                                 : this->parse_declaration_statement(item);
            if (statement != nullptr) {
                module.emplace_back(std::move(statement));
            } else {
                this->synchronize(base, consumed_end, false);
            }
        }

        return module;
    }
}  // namespace Z::Zaban::Langs::ZLang
