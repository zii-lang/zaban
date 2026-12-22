#pragma once

#include <Z/Zaban/BitmaskEnum.hpp>
#include <Z/Zaban/Langs/ZLang/LexerDiagnostic.hpp>
#include <Z/Zaban/Langs/ZLang/ScanResult.hpp>
#include <Z/Zaban/Langs/ZLang/Token.hpp>
#include <Z/Zaban/Langs/ZLang/TokenKind.hpp>
#include <Z/Zaban/Lex/Lexer.hpp>
#include <Z/Zaban/Lex/ScanUtil.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Z/Zaban/SourcePosition.hpp"

namespace Z::Zaban::Langs::ZLang {
    enum class ZLexerInternalState {
        // TODO: delete?
        Error,
        Normal,
        LineComment,
        BlockComment,
        SQString,
        DQString,

        Identifier,

        STATE_NumStart,
        /// Number lexing started with 0
        ZeroStart,
        /// 0x
        HexNumber,
        /// 0o
        OctNumber,
        /// 0b
        BinNumber,
        // 0 [digit] or [digit] scanned and we are now in number mode.
        Number,
        /// [digit]* "." lexed so we don't become float again.
        FloatNumber,
        /// From float mode into scientific mode.
        ScientificNumber,
        STATE_NumEnd,
    };

    enum class TokenFlags : std::uint16_t {
        None             = 0,
        AtLineStart      = 1 << 0,
        WhiteSpaceBefore = 1 << 1,
        DirectiveLine    = 1 << 2,
        Skipped          = 1 << 3,
    };

    constexpr std::string_view to_string(ZLexerInternalState state) {
        switch (state) {
            case ZLexerInternalState::Error:
                return "Error";
            case ZLexerInternalState::Normal:
                return "Normal";
            case ZLexerInternalState::LineComment:
                return "LineComment";
            case ZLexerInternalState::BlockComment:
                return "BlockComment";
            case ZLexerInternalState::SQString:
                return "Single Qoute String";
            case ZLexerInternalState::DQString:
                return "Double Qoute String";
            case ZLexerInternalState::Identifier:
                return "Identifier";

            case ZLexerInternalState::STATE_NumStart:
            case ZLexerInternalState::STATE_NumEnd:
                return "Invalid Number State";
            /// Number lexing started with 0
            case ZLexerInternalState::ZeroStart:
                return "Zero Start";
                /// 0x
            case ZLexerInternalState::HexNumber:
                return "0x";
            /// 0o
            case ZLexerInternalState::OctNumber:
                return "0o";
            /// 0b
            case ZLexerInternalState::BinNumber:
                return "0b";
            // 0 [digit] or [digit] scanned and we are now in number
            // mode.
            case ZLexerInternalState::Number:
                return "Number";
                /// [digit]* "." lexed so we don't become float again.
            case ZLexerInternalState::FloatNumber:
                return "Float";
            /// From float mode into scientific mode.
            case ZLexerInternalState::ScientificNumber:
                return "Scientific";
        }
        return "Unknown Error.";
    }

    inline std::ostream& operator<<(std::ostream&       os,
                                    ZLexerInternalState state) {
        return os << to_string(state);
    }

    enum class ZLexerInvalidationFlag : std::uint8_t {
        None       = 0,
        NeedsScan  = 1 << 0,
        NeedsMerge = 1 << 1,
    };

}  // namespace Z::Zaban::Langs::ZLang

namespace Z::Zaban {
    Z_ENABLE_BITMASK_OPERATORS(Langs::ZLang::ZLexerInvalidationFlag);
    Z_ENABLE_BITMASK_OPERATORS(Langs::ZLang::TokenFlags);
}  // namespace Z::Zaban

namespace Z::Zaban::Langs::ZLang {
    using ZLexerPositionType = std::size_t;
    using ZLexerBufferType   = std::string_view;
    using ZLexerTokenKind    = ZLang::TokenKind;
    using ZLexerTokenType    = ZLang::Token;

    enum class ZLexerSkipResult {
        /// Stopped because the next input is not trivial.
        NonTrivial,

        /// A trivial construct was consumed whole. more trivia can follow it
        /// so the caller keeps skipping rather than assuming a token starts
        /// at the cursor
        Consumed,

        /// A trivial construct started but could not be completed.
        /// For example: an unterminated block comment.
        Incomplete,

        /// All remaining input was consumed successfully.
        EndOfInput,
    };

    static const std::unordered_map<std::string, ZLexerTokenKind>
        ZLangKeywords = {
            {"null", ZLexerTokenKind::Null},
            {"true", ZLexerTokenKind::True},
            {"false", ZLexerTokenKind::False},
            {"let", ZLexerTokenKind::Let},
            {"type", ZLexerTokenKind::Type},
            {"return", ZLexerTokenKind::Return},
            {"struct", ZLexerTokenKind::Struct},
            {"enum", ZLexerTokenKind::Enum},
            {"if", ZLexerTokenKind::If},
            {"endif", ZLexerTokenKind::EndIf},
            {"loop", ZLexerTokenKind::Loop},
            {"endloop", ZLexerTokenKind::EndLoop},
            {"func", ZLexerTokenKind::Func},
            {"vari", ZLexerTokenKind::Vari},
            {"break", ZLexerTokenKind::Break},
            {"continue", ZLexerTokenKind::Continue},
            {"goto", ZLexerTokenKind::Goto},
            {"label", ZLexerTokenKind::Label},
            {"when", ZLexerTokenKind::When},
            {"all", ZLexerTokenKind::All},
            {"else", ZLexerTokenKind::Else},
            {"and", ZLexerTokenKind::And},
            {"or", ZLexerTokenKind::Or},
            {"const", ZLexerTokenKind::Const},
            {"trait", ZLexerTokenKind::Trait},
            {"enforce", ZLexerTokenKind::Enforce},
            {"for", ZLexerTokenKind::For},
            {"self", ZLexerTokenKind::Self},
            {"is", ZLexerTokenKind::Is},
            {"use", ZLexerTokenKind::Use},
            {"pub", ZLexerTokenKind::Pub},
            {"private", ZLexerTokenKind::Private},
    };

    /// Progress inside a quoted literal or a comment. Either can be split
    /// across two buffers, so this has to survive the seam together with the
    /// token start.
    struct ZLexerQuoteProgress {
        /// The last character read was an unconsumed backslash.
        bool escaped = false;
        /// Characters read so far. An escape sequence counts as one, and so
        /// does a multi-byte UTF-8 sequence.
        std::size_t characters = 0;
        /// The last character of a block comment so far was a `*`, so a `/`
        /// closes it.
        bool after_star = false;
        /// The input ended inside a line comment. That ends the comment, so the
        /// lexer is back in the normal state, but in a following buffer the
        /// comment goes on.
        bool in_line_comment = false;
    };

    class ZLexer : public Zaban::Lex::Lexer<ZLexerTokenType, ZLexerPositionType,
                                            ZLexerBufferType> {
       private:
        // ─────────────────────────────────────────────
        // Lexer state
        // ─────────────────────────────────────────────

        ZLexerInternalState _state = ZLexerInternalState::Normal;

        /// Absolute offset at which the token currently being scanned began.
        /// A scan that ends mid-token resumes in the next buffer, where the
        /// opening characters are no longer reachable, so the start has to be
        /// carried across rather than recomputed.
        ZLexerPositionType _token_start = 0;

        /// Carried across buffers for the same reason as _token_start.
        ZLexerQuoteProgress _quote_progress = {};

        /// Every buffer that was concatenated, this one's own first. Empty
        /// until the first concat.
        std::vector<ZLexerBufferType> _parts = {};

        /// What unsettled_tail() returns once there are several parts.
        std::string _tail = {};

        // ─────────────────────────────────────────────
        // Output
        // ─────────────────────────────────────────────

        std::vector<ZLexerTokenType> _tokens = std::vector<ZLexerTokenType>();

        // ─────────────────────────────────────────────
        // Diagnostics
        // ─────────────────────────────────────────────

        ZLexerDiagnosticContext _dc = ZLexerDiagnosticContext();

        // ─────────────────────────────────────────────
        // Token state related to the directive branch
        // ─────────────────────────────────────────────

        TokenFlags _pending = TokenFlags::None;

        // ─────────────────────────────────────────────
        // Pipeline state
        // ─────────────────────────────────────────────

        ZLexerInvalidationFlag _flags = ZLexerInvalidationFlag::NeedsScan |
                                        ZLexerInvalidationFlag::NeedsMerge;

       private:
        // Pipeline

        ZLexerSkipResult skip_trivial();
        void             close_open_construct();

        void concat(ZLexer&&);
        void concat(const ZLexer&);

        void append(ZLexer& chunk);
        void append_scanned(ZLexer& chunk);
        void rescan_as_continuation(ZLexer& chunk);
        void rescan_with_tail(ZLexer& chunk, const std::string& tail);
        [[nodiscard]]
        std::string unsettled_tail() const;

       public:
        explicit ZLexer(ZLexerBufferType&);
        explicit ZLexer(ZLexerBufferType&, ZLexerPositionType);

        void report(ZLexerDiagnosticKind            kind,
                    OffsetRange<ZLexerPositionType> range,
                    std::string_view                reason = {});
        // Cursor

        [[nodiscard]]
        ZLexerBufferType::const_pointer peek() const noexcept;

        [[nodiscard]]
        ZLexerBufferType::const_pointer peek(
            const ZLexerPositionType distance) const noexcept;

        void advance();
        void advance(const ZLexerPositionType);

        bool                         scan() override;
        ScanResult                   scan_impl();
        ScanResult                   scan_fix(ZLexerPositionType start);
        std::vector<ZLexerTokenType> finalize() override;

        void merge();

        // Access
        [[nodiscard]] ZLexerInternalState get_state() const noexcept;
        void                              set_state(ZLexerInternalState state);

        [[nodiscard]] ZLexerBufferType get_buffer() const noexcept;
        void set_buffer(ZLexerBufferType& buffer) override;

        [[nodiscard]] ZLexerPositionType get_offset() override;
        void set_offset(ZLexerPositionType) override;

        [[nodiscard]] ZLexerPositionType get_start_offset() const noexcept;

        [[nodiscard]] ZLexerPositionType get_end_offset() const noexcept;

        [[nodiscard]]
        std::vector<Token>& get_tokens();

        void set_tokens(std::vector<Token>);

        void mark_pending(TokenFlags);
        [[nodiscard]]
        TokenFlags take_pending();

        [[nodiscard]]
        Token& get_token(std::size_t);

        [[nodiscard]]
        Lex::LexerDiagnosticContextBase& diagnostics() override;

        [[nodiscard]]
        bool eob() const;
        [[nodiscard]]
        ZLexerPositionType get_token_start() const noexcept;
        void               mark_token_start(ZLexerPositionType);

        [[nodiscard]]
        ZLexerQuoteProgress& quote_progress() noexcept;

        ZLexer& operator<<(const ZLexer& rhs);
        ZLexer& operator<<(ZLexer&& rhs);
    };

    /** @brief Returns the token that two adjacent tokens spell together, or
     * nullopt when they stay separate. */
    [[nodiscard]]
    std::optional<ZLexerTokenKind> merge_token_kinds(ZLexerTokenKind lhs,
                                                     ZLexerTokenKind rhs);

    constexpr bool is_identifier_start(const char ch) noexcept {
        return ch == '_' || Lex::CharUtil::is_alpha(ch);
    }

    constexpr bool is_identifier_continue(const char ch) noexcept {
        return is_identifier_start(ch) || Lex::CharUtil::is_digit(ch);
    }

    constexpr ZLexerTokenKind classify_identifier(const std::string& text) {
        const auto it = ZLangKeywords.find(text);

        if (it != ZLangKeywords.end()) {
            return it->second;
        }

        return ZLexerTokenKind::Identifier;
    }

    /** @brief The diagnostic for a number that ends right after the prefix or
     * exponent marker which put the lexer in `state`. */
    constexpr ZLexerDiagnosticKind incomplete_number_kind(
        ZLexerInternalState state) {
        switch (state) {
            case ZLexerInternalState::HexNumber:
                return ZLexerDiagnosticKind::ErrorIncompleteHexNumber;
            case ZLexerInternalState::OctNumber:
                return ZLexerDiagnosticKind::ErrorIncompleteOctalNumber;
            case ZLexerInternalState::BinNumber:
                return ZLexerDiagnosticKind::ErrorIncompleteBinaryNumber;
            default:
                return ZLexerDiagnosticKind::ErrorIncompleteScientificNumber;
        }
    }

    constexpr std::string_view incomplete_number_reason(
        ZLexerInternalState state) {
        switch (state) {
            case ZLexerInternalState::HexNumber:
                return "Hexadecimal number is not complete.";
            case ZLexerInternalState::OctNumber:
                return "Octal number is not complete.";
            case ZLexerInternalState::BinNumber:
                return "Binary number is not complete.";
            default:
                return "Scientific number is not complete.";
        }
    }

    constexpr void add_token(ZLexer& lexer, TokenKind kind,
                             ZLexerPositionType start, ZLexerPositionType end) {
        lexer.get_tokens().emplace_back(
            kind, OffsetRange<ZLexerPositionType>(start, end),
            to_underlying(lexer.take_pending()));
    }

    constexpr std::string token_text(const ZLexer&          lexer,
                                     const ZLexerTokenType& token) {
        const auto buffer = lexer.get_buffer();

        const auto begin = static_cast<std::size_t>(token.range.begin -
                                                    lexer.get_start_offset());

        const auto end = static_cast<std::size_t>(token.range.end -
                                                  lexer.get_start_offset());

        if (begin > buffer.size() || end > buffer.size() || begin > end) {
            return {};
        }

        return std::string(buffer.data() + begin, end - begin);
    }
}  // namespace Z::Zaban::Langs::ZLang
