#include <gtest/gtest.h>

#include <Z/Zaban/Langs/ZLang/Lexer.hpp>
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace Z::Zaban::Tests {
    using namespace Z::Zaban::Langs::ZLang;

    static bool flagged(const ZLexerTokenType& t, TokenFlags f) {
        return has(static_cast<TokenFlags>(t.flags), f);
    }

    static void expect_token(std::string_view source, const ZLexerTokenType& t,
                             ZLexerTokenKind  expected_kind,
                             std::string_view expected_text) {
        EXPECT_EQ(t.kind, expected_kind);
        ASSERT_LE(t.range.begin, t.range.end);
        ASSERT_LE(t.range.end, source.size());
        EXPECT_EQ(source.substr(t.range.begin, t.range.end - t.range.begin),
                  expected_text);
    }
    /**
     * Expect: finalize lexer scan.
     * Should: not fail, there are no tokens only EOF.
     */
    TEST(ZLexer, ScanSingleLexerEmptySource) {
        std::string_view source = {""};

        ZLexer                       lexer(source);
        std::vector<ZLexerTokenType> tokens;
        EXPECT_NO_FATAL_FAILURE(tokens = lexer.finalize());

        EXPECT_EQ(1, tokens.size());
        ASSERT_FALSE(tokens.empty());

        const auto& token = tokens.back();
        EXPECT_EQ(ZLexerTokenKind::Eof, token.kind);
    }

    /**
     * Expect: All keywords and other tokens parsed.
     * Should: scan without fail, have all tokens scanned.
     */
    TEST(ZLexer, ScanSingleLexerAllTokens) {
        std::string_view source =
            "+ - * / % | & = ! ~ ^ () [] {} . .. , : :: ; ++ -- && &> || < <= "
            "<< > >= >> > >= >> += -= *= /= %= &= |= == != >>= <<= -> => := ? "
            "?& ?| ?? ?! !! @ @@ @: true false let type return struct enum if "
            "endif loop endloop func vari break continue goto label ^= *> null "
            "when all else and or const trait enforce for self is use pub "
            "private";

        std::array<ZLexerTokenKind, 95> expected = {
            ZLexerTokenKind::Plus,
            ZLexerTokenKind::Minus,
            ZLexerTokenKind::Asterisk,
            ZLexerTokenKind::Slash,
            ZLexerTokenKind::Percent,
            ZLexerTokenKind::Pipe,
            ZLexerTokenKind::Amp,
            ZLexerTokenKind::Equal,
            ZLexerTokenKind::Exclam,
            ZLexerTokenKind::Tilde,
            ZLexerTokenKind::Caret,

            ZLexerTokenKind::LParen,
            ZLexerTokenKind::RParen,
            ZLexerTokenKind::LBrak,
            ZLexerTokenKind::RBrak,
            ZLexerTokenKind::LBrace,
            ZLexerTokenKind::RBrace,

            ZLexerTokenKind::Dot,
            ZLexerTokenKind::DDot,
            ZLexerTokenKind::Comma,
            ZLexerTokenKind::Colon,
            ZLexerTokenKind::ColonColon,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::PlusPlus,
            ZLexerTokenKind::MinusMinus,
            ZLexerTokenKind::AmpAmp,
            ZLexerTokenKind::AmpOp,
            ZLexerTokenKind::PipePipe,

            ZLexerTokenKind::Lesser,
            ZLexerTokenKind::LesserEqual,
            ZLexerTokenKind::LesserLesser,

            // > >= >>
            ZLexerTokenKind::Greater,
            ZLexerTokenKind::GreaterEqual,
            ZLexerTokenKind::GreaterGreater,

            // > >= >>
            ZLexerTokenKind::Greater,
            ZLexerTokenKind::GreaterEqual,
            ZLexerTokenKind::GreaterGreater,

            ZLexerTokenKind::PlusEqual,
            ZLexerTokenKind::MinusEqual,
            ZLexerTokenKind::AsteriskEqual,
            ZLexerTokenKind::SlashEqual,
            ZLexerTokenKind::PercentEqual,
            ZLexerTokenKind::AmpEqual,
            ZLexerTokenKind::PipeEqual,
            ZLexerTokenKind::EqualEqual,
            ZLexerTokenKind::ExclamEqual,
            ZLexerTokenKind::GreaterGreaterEqual,
            ZLexerTokenKind::LesserLesserEqual,

            ZLexerTokenKind::Arrow,
            ZLexerTokenKind::EqualBig,

            ZLexerTokenKind::ColonEqual,
            ZLexerTokenKind::Qmark,

            ZLexerTokenKind::QAmp,
            ZLexerTokenKind::QPipe,
            ZLexerTokenKind::DQmark,
            ZLexerTokenKind::QExclam,
            ZLexerTokenKind::DExclam,

            ZLexerTokenKind::AtSign,
            ZLexerTokenKind::DAtSign,
            ZLexerTokenKind::AtColon,

            ZLexerTokenKind::True,
            ZLexerTokenKind::False,
            ZLexerTokenKind::Let,
            ZLexerTokenKind::Type,
            ZLexerTokenKind::Return,
            ZLexerTokenKind::Struct,
            ZLexerTokenKind::Enum,
            ZLexerTokenKind::If,
            ZLexerTokenKind::EndIf,
            ZLexerTokenKind::Loop,
            ZLexerTokenKind::EndLoop,
            ZLexerTokenKind::Func,
            ZLexerTokenKind::Vari,
            ZLexerTokenKind::Break,
            ZLexerTokenKind::Continue,
            ZLexerTokenKind::Goto,
            ZLexerTokenKind::Label,

            ZLexerTokenKind::CaretEqual,
            ZLexerTokenKind::AsteriskOp,
            ZLexerTokenKind::Null,
            ZLexerTokenKind::When,
            ZLexerTokenKind::All,
            ZLexerTokenKind::Else,
            ZLexerTokenKind::And,
            ZLexerTokenKind::Or,
            ZLexerTokenKind::Const,
            ZLexerTokenKind::Trait,
            ZLexerTokenKind::Enforce,
            ZLexerTokenKind::For,
            ZLexerTokenKind::Self,
            ZLexerTokenKind::Is,
            ZLexerTokenKind::Use,
            ZLexerTokenKind::Pub,
            ZLexerTokenKind::Private,

            ZLexerTokenKind::Eof,
        };

        ZLexer lexer(source);

        std::vector<ZLexerTokenType> actual = lexer.finalize();

        // Actual scan size should be the same size of expected tokens size.
        ASSERT_EQ(actual.size(), expected.size());

        // Actual scan should eb the same as expected scan.
        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(actual[i].kind, expected[i]) << "Token index: " << i;
        }

        auto& diagnostics = lexer.diagnostics();

        // Expect to have no errors.
        EXPECT_FALSE(diagnostics.has_errors());

        // Expect the concat time to be zero.
        EXPECT_EQ(diagnostics.concat_count(), 0);

        // Expect scan time to be once.
        EXPECT_EQ(diagnostics.scan_count(), 1);
    }

    class ZLexerNumericTest
        : public ::testing::TestWithParam<std::string_view> {};

    /**
     * Expect: Scan hex, octal, binary, decimal, float and scientific numbers.
     * Should:
     *  - Scan numeric numbers.
     */
    TEST_P(ZLexerNumericTest, SingleNumericScan) {
        const std::string_view source = GetParam();

        ZLexerBufferType buffer(source.begin(), source.end());
        ZLexer           lexer(buffer);

        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 2);

        EXPECT_EQ(tokens[0].kind, ZLexerTokenKind::Numeric);
        EXPECT_EQ(tokens[1].kind, ZLexerTokenKind::Eof);

        EXPECT_EQ(length<std::size_t>(tokens[0].range), source.size());
    }

    INSTANTIATE_TEST_SUITE_P(
        NumericLiterals, ZLexerNumericTest,
        ::testing::Values("0", "1", "42", "123456789", "0x0", "0x1", "0xFF",
                          "0x123ABC", "0o0", "0o123", "0o777", "0b0", "0b1",
                          "0b101010", "0.0", "1.0", "1.5", "123.456", ".5",
                          ".123", "1e0", "1e10", "1E10", "1.5e10", "1.5e-10",
                          "1.5e+10", "0.", "1.", "1.e5", "007"));

    class ZLexerInvalidNumericTest
        : public ::testing::TestWithParam<std::string_view> {};

    /**
     * Expect: Scan invalid numeric values.
     * Shoud: Report error.
     */
    TEST_P(ZLexerInvalidNumericTest, SingleInvalidNumericScan) {
        const std::string_view source = GetParam();

        ZLexerBufferType buffer(source.begin(), source.end());
        ZLexer           lexer(buffer);

        EXPECT_FALSE(lexer.scan());

        const auto tokens = lexer.finalize();

        EXPECT_TRUE(lexer.diagnostics().has_errors());
    }

    INSTANTIATE_TEST_SUITE_P(InvalidNumericLiterals, ZLexerInvalidNumericTest,
                             ::testing::Values("0x", "0X", "0o", "0O", "0b",
                                               "0B", "1e", "1E", "1e+", "1e-",
                                               "0xG", "0x12G", "0b102",
                                               "0o89"));

    /**
     * Expect:
     *  - lexer1 and lexer2 scan independently.
     *  - The split occurs between complete tokens.
     *  - Concatenating them produces the same token stream as the full source.
     */
    TEST(ZLexer, ConcatCompleteBuffers) {
        std::string_view source1 = "let x = 42;";
        std::string_view source2 = "return x + 1;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        // Both buffers should scan independently without incomplete state.
        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());

        // Neither lexer should have errors before concatenation.
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_FALSE(lexer2.diagnostics().has_errors());

        // Concatenate lexer2 into lexer1.
        lexer1 << lexer2;

        const auto tokens = lexer1.finalize();

        const std::array expected = {
            ZLexerTokenKind::Let,       ZLexerTokenKind::Identifier,
            ZLexerTokenKind::Equal,     ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Return,    ZLexerTokenKind::Identifier,
            ZLexerTokenKind::Plus,      ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Eof,
        };

        ASSERT_EQ(tokens.size(), expected.size());

        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(tokens[i].kind, expected[i]) << "Token index: " << i;
        }

        auto& diagnostics = lexer1.diagnostics();

        EXPECT_FALSE(diagnostics.has_errors());

        // Since the split is between complete tokens, concat should not need
        // to continue scanning an incomplete token.
        EXPECT_EQ(diagnostics.concat_count(), 1);

        // If there was error in scan of second lexer since we scanned 1 and 2
        // a new scan counts as third scan. but here we have two separate scans.
        EXPECT_EQ(diagnostics.scan_count(), 2);
    }

    /**
     * Expect:
     *  - lexer1, lexer2 and lexer3 scan independently.
     *  - All splits occur between complete tokens.
     *  - Concatenating them produces one correct token stream.
     */
    TEST(ZLexer, ConcatThreeCompleteBuffers) {
        std::string_view source1 = "let x = 42;";
        std::string_view source2 = "return x + 1;";
        std::string_view source3 = "break continue;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        // All buffers should scan independently.
        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());
        ASSERT_TRUE(lexer3.scan());

        // No lexer should have errors.
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_FALSE(lexer2.diagnostics().has_errors());
        EXPECT_FALSE(lexer3.diagnostics().has_errors());

        // Concatenate all lexers.
        lexer1 << std::move(lexer2) << std::move(lexer3);

        const auto tokens = lexer1.finalize();

        const std::array expected = {
            // lexer1
            ZLexerTokenKind::Let,
            ZLexerTokenKind::Identifier,
            ZLexerTokenKind::Equal,
            ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            // lexer2
            ZLexerTokenKind::Return,
            ZLexerTokenKind::Identifier,
            ZLexerTokenKind::Plus,
            ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            // lexer3
            ZLexerTokenKind::Break,
            ZLexerTokenKind::Continue,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Eof,
        };

        ASSERT_EQ(tokens.size(), expected.size());

        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(tokens[i].kind, expected[i]) << "Token index: " << i;
        }

        auto& diagnostics = lexer1.diagnostics();

        EXPECT_FALSE(diagnostics.has_errors());

        // Two concatenation operations.
        EXPECT_EQ(diagnostics.concat_count(), 2);

        EXPECT_EQ(diagnostics.scan_count(), 3);
    }

    /**
     * Expect:
     *  - lexer1 ends in the middle of an identifier.
     *  - lexer2 starts with the remaining identifier characters.
     *  - Concatenating them reconstructs a single Identifier token.
     */
    TEST(ZLexer, ConcatThreeBuffersIdentifierSplit) {
        std::string_view source1 = "let hel";
        std::string_view source2 = "lo = 42;";
        std::string_view source3 = "return hello;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        // Scan all buffers independently.
        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());
        ASSERT_TRUE(lexer3.scan());

        // No lexer should have errors.
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_FALSE(lexer2.diagnostics().has_errors());
        EXPECT_FALSE(lexer3.diagnostics().has_errors());

        // lexer1 ended in the middle of an identifier.
        // lexer1 + lexer2 should reconstruct: "hello".
        lexer1 << std::move(lexer2) << std::move(lexer3);

        const auto tokens = lexer1.finalize();

        const std::array expected = {
            ZLexerTokenKind::Let,
            ZLexerTokenKind::Identifier,  // hello
            ZLexerTokenKind::Equal,      ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Return,
            ZLexerTokenKind::Identifier,  // hello
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Eof,
        };

        ASSERT_EQ(tokens.size(), expected.size());

        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(tokens[i].kind, expected[i]) << "Token index: " << i;
        }

        auto& diagnostics = lexer1.diagnostics();

        EXPECT_FALSE(diagnostics.has_errors());

        // Two concatenation operations.
        EXPECT_EQ(diagnostics.concat_count(), 2);

        // Three lexer scans.
        EXPECT_EQ(diagnostics.scan_count(), 3);
    }

    /**
     * Expect:
     *  - lexer1 ends in the middle of a numeric literal.
     *  - lexer2 starts with the remaining numeric characters.
     *  - Concatenating them reconstructs a single Numeric token.
     */
    TEST(ZLexer, ConcatThreeBuffersNumberSplit) {
        std::string_view source1 = "let x = 12";
        std::string_view source2 = "34 + 1;";
        std::string_view source3 = "return 5678;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        // Scan all buffers independently.
        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());
        ASSERT_TRUE(lexer3.scan());

        // No lexer should have errors.
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_FALSE(lexer2.diagnostics().has_errors());
        EXPECT_FALSE(lexer3.diagnostics().has_errors());

        // lexer1 ends in the middle of the numeric literal "1234".
        lexer1 << std::move(lexer2) << std::move(lexer3);

        const auto tokens = lexer1.finalize();

        const std::array expected = {
            // "let x = 1234 + 1;"
            ZLexerTokenKind::Let,
            ZLexerTokenKind::Identifier,
            ZLexerTokenKind::Equal,
            ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Plus,
            ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            // "return 5678;"
            ZLexerTokenKind::Return,
            ZLexerTokenKind::Numeric,
            ZLexerTokenKind::Semicolon,

            ZLexerTokenKind::Eof,
        };

        ASSERT_EQ(tokens.size(), expected.size());

        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(tokens[i].kind, expected[i]) << "Token index: " << i;
        }

        auto& diagnostics = lexer1.diagnostics();

        EXPECT_FALSE(diagnostics.has_errors());

        // Two concatenation operations.
        EXPECT_EQ(diagnostics.concat_count(), 2);

        // Three lexer scans.
        EXPECT_EQ(diagnostics.scan_count(), 3);
    }

    TEST(ZLexer, StartAndEndPositions) {
        std::string_view source1 = "let x = 12";
        std::string_view source2 = "let x = 12;";
        std::string_view source3 = "let x = 12;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        // Scan all buffers independently.
        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());
        ASSERT_TRUE(lexer3.scan());

        ASSERT_TRUE(lexer1.get_end_offset() == lexer2.get_start_offset());
    }

    TEST(ZLexer, HashBeforeIf) {
        // The space matters: "#if" and "x" would spell "#ifx".
        std::string_view source1 = "#if";
        std::string_view source2 = " x";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_FALSE(lexer2.diagnostics().has_errors());

        lexer1 << std::move(lexer2);
        const auto tokens = lexer1.finalize();

        // 4 becaus it has one EOF at the end
        ASSERT_EQ(tokens.size(), 4);
        ASSERT_EQ(tokens[0].kind, ZLexerTokenKind::Hash);
        ASSERT_EQ(tokens[1].kind, ZLexerTokenKind::If);
        ASSERT_EQ(tokens[2].kind, ZLexerTokenKind::Identifier);
    }

    TEST(ZLexer, TokenFlagsSingleBuffer) {
        std::string_view source = "x\n#if y\n  z";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 6);

        EXPECT_EQ(tokens[0].kind, ZLexerTokenKind::Identifier);
        EXPECT_TRUE(flagged(tokens[0], TokenFlags::AtLineStart));
        EXPECT_FALSE(flagged(tokens[0], TokenFlags::WhiteSpaceBefore));

        EXPECT_EQ(tokens[1].kind, ZLexerTokenKind::Hash);
        EXPECT_EQ(tokens[1].flags, to_underlying(TokenFlags::AtLineStart |
                                                 TokenFlags::WhiteSpaceBefore));

        EXPECT_EQ(tokens[2].kind, ZLexerTokenKind::If);
        EXPECT_EQ(tokens[2].flags, 0);

        EXPECT_EQ(tokens[3].kind, ZLexerTokenKind::Identifier);
        EXPECT_FALSE(flagged(tokens[3], TokenFlags::AtLineStart));
        EXPECT_TRUE(flagged(tokens[3], TokenFlags::WhiteSpaceBefore));

        EXPECT_EQ(tokens[4].kind, ZLexerTokenKind::Identifier);
        EXPECT_TRUE(flagged(tokens[4], TokenFlags::AtLineStart));
    }

    /**
     * Expect: every token's range is half-open and spells the token.
     * Should: hold for keywords, identifiers, numerics and single-char
     * punctuation alike.
     * TODO: Punctuation -> emitting it as
     * (start, start) leaves a zero-length range that silently spells "".
     */
    TEST(ZLexer, TokenRangesAreHalfOpen) {
        std::string_view source = "let x = 42;";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 6);

        expect_token(source, tokens[0], ZLexerTokenKind::Let, "let");
        expect_token(source, tokens[1], ZLexerTokenKind::Identifier, "x");
        expect_token(source, tokens[2], ZLexerTokenKind::Equal, "=");
        expect_token(source, tokens[3], ZLexerTokenKind::Numeric, "42");
        expect_token(source, tokens[4], ZLexerTokenKind::Semicolon, ";");

        // Eof is the one legitimately empty range.
        EXPECT_EQ(tokens[5].kind, ZLexerTokenKind::Eof);
        EXPECT_EQ(tokens[5].range.begin, tokens[5].range.end);
    }

    /**
     * Expect: no token but Eof is zero-length.
     * Should: a range that spells nothing means every consumer that reads a
     * token by its range sees an empty string.
     */
    TEST(ZLexer, OnlyEofHasAnEmptyRange) {
        std::string_view source = "a + b; (c) [d] {e} x.y";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        for (const auto& t: lexer.finalize()) {
            if (t.kind == ZLexerTokenKind::Eof) continue;

            EXPECT_LT(t.range.begin, t.range.end)
                << "zero-length range for " << to_string(t.kind);
        }
    }

    /**
     * Expect: a quoted literal becomes one String token.
     * Should: the range covers the quotes, so the spelling round-trips. Before
     * this was pinned the quotes were consumed silently and the payload lexed
     * as ordinary identifiers, which no kind-only assertion noticed.
     */
    TEST(ZLexer, StringLiteralsProduceStringTokens) {
        std::string_view source = "\"ab\" '' \"\" \"a\\\"b\"";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 5);

        expect_token(source, tokens[0], ZLexerTokenKind::String, "\"ab\"");
        expect_token(source, tokens[1], ZLexerTokenKind::Char, "''");
        expect_token(source, tokens[2], ZLexerTokenKind::String, "\"\"");

        // The escaped quote does not end the literal.
        expect_token(source, tokens[3], ZLexerTokenKind::String, "\"a\\\"b\"");

        EXPECT_EQ(tokens[4].kind, ZLexerTokenKind::Eof);
    }

    /**
     * Expect: a string keeps its payload out of the token stream.
     * Should: characters that would otherwise lex as operators stay inside the
     * one String token.
     */
    TEST(ZLexer, StringPayloadIsNotLexed) {
        std::string_view source = "\"a + b == c\"";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 2);

        expect_token(source, tokens[0], ZLexerTokenKind::String,
                     "\"a + b == c\"");
        EXPECT_EQ(tokens[1].kind, ZLexerTokenKind::Eof);
    }

    /**
     * Expect: a merged multi-char operator spans both of its characters.
     * Should: merging two single-char tokens has to widen the range, not just
     * rewrite the kind.
     */
    TEST(ZLexer, MergedOperatorRangesSpanBothCharacters) {
        std::string_view source = "a == b != c";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 6);

        expect_token(source, tokens[0], ZLexerTokenKind::Identifier, "a");
        expect_token(source, tokens[1], ZLexerTokenKind::EqualEqual, "==");
        expect_token(source, tokens[2], ZLexerTokenKind::Identifier, "b");
        expect_token(source, tokens[3], ZLexerTokenKind::ExclamEqual, "!=");
        expect_token(source, tokens[4], ZLexerTokenKind::Identifier, "c");
    }

    /**
     * Expect: consecutive buffers are offset-contiguous.
     * Should: the second buffer's first character sits exactly at the first
     * buffer's end offset. A gap there makes every range in the second buffer
     * index the concatenated source one character off.
     */
    TEST(ZLexer, ConcatenatedBuffersAreOffsetContiguous) {
        std::string_view source1 = "let hel";
        std::string_view source2 = "lo = 42;";

        // What the two buffers spell once joined.
        const std::string whole = std::string(source1) + std::string(source2);

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        EXPECT_EQ(lexer1.get_start_offset(), 0u);
        EXPECT_EQ(lexer1.get_end_offset(), source1.size());
        EXPECT_EQ(lexer2.get_start_offset(), lexer1.get_end_offset());
        EXPECT_EQ(lexer2.get_end_offset(), whole.size());

        ASSERT_TRUE(lexer1.scan());
        ASSERT_TRUE(lexer2.scan());

        lexer1 << std::move(lexer2);
        const auto tokens = lexer1.finalize();

        ASSERT_EQ(tokens.size(), 6);

        // Ranges index the joined source, and the split identifier is one
        // token spanning the seam.
        expect_token(whole, tokens[0], ZLexerTokenKind::Let, "let");
        expect_token(whole, tokens[1], ZLexerTokenKind::Identifier, "hello");
        expect_token(whole, tokens[2], ZLexerTokenKind::Equal, "=");
        expect_token(whole, tokens[3], ZLexerTokenKind::Numeric, "42");
        expect_token(whole, tokens[4], ZLexerTokenKind::Semicolon, ";");
    }

    /**
     * Expect: a string literal split across two buffers reconstructs.
     * Should: the String carries the offset of its opening quote from the
     * previous buffer, and everything after the seam keeps its true position.
     */
    TEST(ZLexer, ConcatStringSplitAcrossBuffers) {
        std::string_view source1 = "let s = \"ab";
        std::string_view source2 = "cd\";";

        const std::string whole = std::string(source1) + std::string(source2);

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        // The first buffer ends inside the literal, so it reports that more
        // input is needed and stays in the string state.
        EXPECT_FALSE(lexer1.scan());
        EXPECT_NE(lexer1.get_state(), ZLexerInternalState::Normal);

        // Scanned on its own the tail is meaningless -- it opens a string it
        // never closes. concat discards this result and rescans in context.
        lexer2.scan();

        lexer1 << std::move(lexer2);
        const auto tokens = lexer1.finalize();

        ASSERT_EQ(tokens.size(), 6);

        expect_token(whole, tokens[0], ZLexerTokenKind::Let, "let");
        expect_token(whole, tokens[1], ZLexerTokenKind::Identifier, "s");
        expect_token(whole, tokens[2], ZLexerTokenKind::Equal, "=");
        expect_token(whole, tokens[3], ZLexerTokenKind::String, "\"abcd\"");
        expect_token(whole, tokens[4], ZLexerTokenKind::Semicolon, ";");

        EXPECT_EQ(tokens[5].kind, ZLexerTokenKind::Eof);
        EXPECT_EQ(tokens[5].range.begin, whole.size());
    }

    /**
     * Expect: a literal spanning three buffers still reconstructs.
     * Should: the token start survives every seam, not just the first. Each
     * concat leaves _buffer untouched, so resuming from the buffer's end
     * rather than from the scan position loses one buffer's worth of offset
     * per extra seam.
     */
    TEST(ZLexer, ConcatStringSplitAcrossThreeBuffers) {
        std::string_view source1 = "let s = \"ab";
        std::string_view source2 = "cd";
        std::string_view source3 = "ef\";";

        const std::string whole =
            std::string(source1) + std::string(source2) + std::string(source3);

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        lexer1.scan();
        lexer2.scan();
        lexer3.scan();

        lexer1 << std::move(lexer2) << std::move(lexer3);
        const auto tokens = lexer1.finalize();

        ASSERT_EQ(tokens.size(), 6);

        expect_token(whole, tokens[0], ZLexerTokenKind::Let, "let");
        expect_token(whole, tokens[1], ZLexerTokenKind::Identifier, "s");
        expect_token(whole, tokens[2], ZLexerTokenKind::Equal, "=");
        expect_token(whole, tokens[3], ZLexerTokenKind::String, "\"abcdef\"");
        expect_token(whole, tokens[4], ZLexerTokenKind::Semicolon, ";");

        EXPECT_EQ(tokens[5].kind, ZLexerTokenKind::Eof);
        EXPECT_EQ(tokens[5].range.begin, whole.size());
    }

    /**
     * Expect: a block comment spanning three buffers stays trivia.
     * Should: it produces no token, and the code after it keeps its true
     * offsets. Comments resume through the same path as literals.
     */
    TEST(ZLexer, ConcatBlockCommentSplitAcrossBuffers) {
        std::string_view source1 = "let /* a ";
        std::string_view source2 = " b ";
        std::string_view source3 = " c */ x;";

        const std::string whole =
            std::string(source1) + std::string(source2) + std::string(source3);

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());

        lexer1.scan();
        lexer2.scan();
        lexer3.scan();

        lexer1 << std::move(lexer2) << std::move(lexer3);
        const auto tokens = lexer1.finalize();

        ASSERT_EQ(tokens.size(), 4);

        expect_token(whole, tokens[0], ZLexerTokenKind::Let, "let");
        expect_token(whole, tokens[1], ZLexerTokenKind::Identifier, "x");
        expect_token(whole, tokens[2], ZLexerTokenKind::Semicolon, ";");

        EXPECT_EQ(tokens[3].kind, ZLexerTokenKind::Eof);
    }
    static ZLexerDiagnosticContext& diags(ZLexer& lexer) {
        return static_cast<ZLexerDiagnosticContext&>(lexer.diagnostics());
    }

    /// The first diagnostic of `kind`, or nullopt when none was recorded.
    static std::optional<ZLexerDiagnostic> diagnostic_of(
        ZLexer& lexer, ZLexerDiagnosticKind kind) {
        auto all = diags(lexer).all();

        const auto it = std::ranges::find_if(
            all, [kind](ZLexerDiagnostic& d) { return d.kind() == kind; });

        if (it == all.end()) {
            return std::nullopt;
        }

        return *it;
    }

    /**
     * Expect: trivia at the end of a buffer still completes the scan.
     * Should: EndOfInput out of skip_trivial() means the buffer was consumed,
     * not that a token was left open, so scan() reports success and finalize()
     * has nothing left to rescan.
     */
    class ZLexerTrailingTriviaTest
        : public ::testing::TestWithParam<std::string_view> {};

    TEST_P(ZLexerTrailingTriviaTest, ScanCompletes) {
        const std::string source =
            std::string("let x = 42;") + std::string(GetParam());

        ZLexerBufferType buffer(source);
        ZLexer           lexer(buffer);

        EXPECT_TRUE(lexer.scan());
        EXPECT_EQ(lexer.get_state(), ZLexerInternalState::Normal);

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 6);
        EXPECT_EQ(tokens[5].kind, ZLexerTokenKind::Eof);
        EXPECT_FALSE(lexer.diagnostics().has_errors());

        // A second scan inside finalize() would mean the flag never cleared.
        EXPECT_EQ(lexer.diagnostics().scan_count(), 1);
    }

    INSTANTIATE_TEST_SUITE_P(TrailingTrivia, ZLexerTrailingTriviaTest,
                             ::testing::Values("", " ", "\n", "\r\n", "   \n",
                                               "\t", "// trailing",
                                               "/* done */", "\t// x\n",
                                               "/* a */ // b\n"));

    /**
     * Expect: trivia between two tokens never becomes a token of its own.
     * Should: a comment that closes mid-buffer leaves the cursor on trivia,
     * and skipping has to continue rather than hand that byte to scan_impl().
     */
    TEST(ZLexer, TriviaAfterClosedCommentIsNotAToken) {
        std::string_view source = "x /* a */ y // z\n";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 3);
        expect_token(source, tokens[0], ZLexerTokenKind::Identifier, "x");
        expect_token(source, tokens[1], ZLexerTokenKind::Identifier, "y");
        EXPECT_EQ(tokens[2].kind, ZLexerTokenKind::Eof);

        EXPECT_FALSE(lexer.diagnostics().has_errors());
    }

    /**
     * Expect: a string the source never closes is diagnosed at finalize().
     */
    TEST(ZLexer, UnterminatedDoubleQuotedStringIsDiagnosed) {
        std::string_view source = "let s = \"abc";

        ZLexer lexer(source);
        EXPECT_FALSE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 5);
        expect_token(source, tokens[3], ZLexerTokenKind::String, "\"abc");
        EXPECT_EQ(tokens[4].kind, ZLexerTokenKind::Eof);

        EXPECT_EQ(lexer.diagnostics().error_count(), 1);

        auto d =
            diagnostic_of(lexer, ZLexerDiagnosticKind::ErrorUnterminatedString);
        ASSERT_TRUE(d.has_value());
        EXPECT_EQ(d->range().begin, 8u);
        EXPECT_EQ(d->range().end, source.size());
    }

    /**
     * Expect: the single-quoted form is diagnosed the same way.
     */
    TEST(ZLexer, UnterminatedSingleQuotedStringIsDiagnosed) {
        std::string_view source = "let c = 'a";

        ZLexer lexer(source);
        EXPECT_FALSE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 5);
        expect_token(source, tokens[3], ZLexerTokenKind::Char, "'a");

        auto d =
            diagnostic_of(lexer, ZLexerDiagnosticKind::ErrorUnterminatedString);
        ASSERT_TRUE(d.has_value());
        EXPECT_EQ(d->range().begin, 8u);
        EXPECT_EQ(d->range().end, source.size());
    }

    /**
     * Expect: an unterminated block comment is diagnosed, and the range starts
     * at the opener.
     */
    TEST(ZLexer, UnterminatedBlockCommentKeepsOpenerOffset) {
        std::string_view source = "let a = 1; /* x";

        ZLexer lexer(source);
        EXPECT_FALSE(lexer.scan());

        const auto tokens = lexer.finalize();

        // The comment itself contributes no token.
        ASSERT_EQ(tokens.size(), 6);
        EXPECT_EQ(tokens[5].kind, ZLexerTokenKind::Eof);

        auto d = diagnostic_of(lexer,
                               ZLexerDiagnosticKind::ErrorUnterminatedComment);
        ASSERT_TRUE(d.has_value());

        // 11 is the '/', not the offset of the '1' scanned before it.
        EXPECT_EQ(d->range().begin, 11u);
        EXPECT_EQ(d->range().end, source.size());
    }

    /**
     * Expect: a byte no ZLang token can begin with is reported and keeps its
     * span.
     */
    TEST(ZLexer, InvalidCharacterIsDiagnosedAndKeepsItsSpan) {
        std::string_view source = "let $ = 1;";

        ZLexer lexer(source);
        EXPECT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 6);
        expect_token(source, tokens[1], ZLexerTokenKind::Dummy, "$");

        EXPECT_EQ(lexer.diagnostics().error_count(), 1);

        auto d =
            diagnostic_of(lexer, ZLexerDiagnosticKind::ErrorInvalidCharacter);
        ASSERT_TRUE(d.has_value());
        EXPECT_EQ(d->range().begin, 4u);
        EXPECT_EQ(d->range().end, 5u);
    }

    /**
     * Expect: every recognized escape leaves the literal clean.
     */
    TEST(ZLexer, ValidEscapeSequencesAreAccepted) {
        std::string_view source = R"("\n\r\t\0\\\'\"")";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 2);
        expect_token(source, tokens[0], ZLexerTokenKind::String, source);
        EXPECT_FALSE(lexer.diagnostics().has_errors());
    }

    /**
     * Expect: an unrecognized escape is reported but does not stop the scan.
     */
    TEST(ZLexer, InvalidEscapeSequenceIsDiagnosed) {
        std::string_view source = R"("a\q")";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());

        const auto tokens = lexer.finalize();

        ASSERT_EQ(tokens.size(), 2);
        expect_token(source, tokens[0], ZLexerTokenKind::String, source);

        auto d = diagnostic_of(
            lexer, ZLexerDiagnosticKind::ErrorInvalidEscapeSequence);
        ASSERT_TRUE(d.has_value());

        // The span covers the backslash and the character it escaped.
        EXPECT_EQ(d->range().begin, 2u);
        EXPECT_EQ(d->range().end, 4u);
    }

    /**
     * Expect: an incomplete numeric literal carries a span, not a point.
     */
    TEST(ZLexer, IncompleteNumberDiagnosticHasNonEmptyRange) {
        std::string_view source = "0x";

        ZLexer lexer(source);
        EXPECT_FALSE(lexer.scan());

        lexer.finalize();

        auto d = diagnostic_of(lexer,
                               ZLexerDiagnosticKind::ErrorIncompleteHexNumber);
        ASSERT_TRUE(d.has_value());

        EXPECT_EQ(d->range().begin, 0u);
        EXPECT_EQ(d->range().end, 2u);
        EXPECT_GT(length(d->range()), 0u);
    }

    /**
     * Expect: an error found in one chunk survives the concat that splices it.
     */
    TEST(ZLexer, ConcatCarriesDiagnosticsFromRhs) {
        std::string_view source1 = "let x = ";
        std::string_view source2 = "$;";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        lexer1.scan();
        lexer2.scan();

        // Before the concat the error belongs to the rhs alone.
        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        EXPECT_TRUE(lexer2.diagnostics().has_errors());

        lexer1 << lexer2;
        lexer1.finalize();

        EXPECT_EQ(lexer1.diagnostics().error_count(), 1);

        auto d =
            diagnostic_of(lexer1, ZLexerDiagnosticKind::ErrorInvalidCharacter);
        ASSERT_TRUE(d.has_value());

        // Offsets are absolute, so it still points into the whole source.
        EXPECT_EQ(d->range().begin, source1.size());
    }

    /**
     * Expect: a chunk that has to be rescanned contributes no diagnostics from
     * the scan that was thrown away.
     */
    TEST(ZLexer, ConcatDropsDiagnosticsFromDiscardedRescan) {
        std::string_view source1 = "let s = \"a";
        std::string_view source2 = R"(\q";)";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        lexer1.scan();
        lexer2.scan();

        // Scanned alone, the backslash is not a token ZLang knows.
        EXPECT_TRUE(lexer2.diagnostics().has_errors());

        lexer1 << std::move(lexer2);
        const auto tokens = lexer1.finalize();

        // Exactly one error, and it is the escape
        EXPECT_EQ(lexer1.diagnostics().error_count(), 1);
        EXPECT_FALSE(
            diagnostic_of(lexer1, ZLexerDiagnosticKind::ErrorInvalidCharacter)
                .has_value());

        auto d = diagnostic_of(
            lexer1, ZLexerDiagnosticKind::ErrorInvalidEscapeSequence);
        ASSERT_TRUE(d.has_value());
        EXPECT_EQ(d->range().begin, 10u);
        EXPECT_EQ(d->range().end, 12u);

        ASSERT_EQ(tokens.size(), 6);
        EXPECT_EQ(tokens[3].kind, ZLexerTokenKind::String);
    }

    /**
     * Expect: a string that opens in one chunk and closes in none is diagnosed
     * once, at the end of the chain.
     */
    TEST(ZLexer, ConcatUnterminatedStringIsDiagnosedOnce) {
        std::string_view source1 = "let s = \"ab";
        std::string_view source2 = "cd";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());

        lexer1.scan();
        lexer2.scan();

        lexer1 << std::move(lexer2);
        const auto tokens = lexer1.finalize();

        EXPECT_EQ(lexer1.diagnostics().error_count(), 1);

        auto d = diagnostic_of(lexer1,
                               ZLexerDiagnosticKind::ErrorUnterminatedString);
        ASSERT_TRUE(d.has_value());
        EXPECT_EQ(d->range().begin, 8u);
        EXPECT_EQ(d->range().end, source1.size() + source2.size());

        ASSERT_EQ(tokens.size(), 5);
        EXPECT_EQ(tokens[3].kind, ZLexerTokenKind::String);
        EXPECT_EQ(tokens[4].kind, ZLexerTokenKind::Eof);
    }

    /**
     * Expect: a number ends at the first character that cannot continue it.
     * Should: every form is followed directly by punctuation here. Prefixed
     * numbers used to need whitespace after them and were dropped otherwise.
     */
    TEST(ZLexer, NumbersEndAtPunctuation) {
        std::string_view source = "f(0xFF,0o17,0b101)+1.+.5e-3-2E+4;a[0]";

        ZLexer lexer(source);
        ASSERT_TRUE(lexer.scan());
        const auto tokens = lexer.finalize();
        EXPECT_FALSE(lexer.diagnostics().has_errors());

        std::vector<std::string_view> numbers;
        for (const auto& t: tokens) {
            if (t.kind == ZLexerTokenKind::Numeric) {
                numbers.push_back(
                    source.substr(t.range.begin, length(t.range)));
            }
        }
        EXPECT_EQ(numbers,
                  (std::vector<std::string_view>{"0xFF", "0o17", "0b101", "1.",
                                                 ".5e-3", "2E+4", "0"}));
    }

    /**
     * Expect: a malformed number is one bad token, and lexing goes on.
     */
    TEST(ZLexer, MalformedNumberDoesNotLoseTheRestOfTheSource) {
        std::string_view source = "let a = 0b102; let b = 0x; let c = 1e;";

        ZLexer lexer(source);
        EXPECT_FALSE(lexer.scan());
        const auto tokens = lexer.finalize();

        EXPECT_EQ(lexer.diagnostics().error_count(), 3);
        ASSERT_EQ(tokens.size(), 16);
        expect_token(source, tokens[3], ZLexerTokenKind::Numeric, "0b102");
        expect_token(source, tokens[8], ZLexerTokenKind::Numeric, "0x");
        expect_token(source, tokens[13], ZLexerTokenKind::Numeric, "1e");
    }

    /**
     * Expect: a char literal holds at most one character.
     * Should: an escape and a multi-byte character count as one. Whether the
     * character fits one byte is a static check.
     */
    TEST(ZLexer, CharLiteralsHoldOneCharacter) {
        std::string_view valid = R"('' 'a' '\n' '\'' '\\' 'é' '"')";

        ZLexer lexer(valid);
        ASSERT_TRUE(lexer.scan());
        const auto tokens = lexer.finalize();
        ASSERT_EQ(tokens.size(), 8);
        for (std::size_t i = 0; i < 7; ++i) {
            EXPECT_EQ(tokens[i].kind, ZLexerTokenKind::Char);
        }
        EXPECT_FALSE(lexer.diagnostics().has_errors());

        std::string_view invalid = "'ab' x";
        ZLexer           bad(invalid);
        const auto       bad_tokens = bad.finalize();
        expect_token(invalid, bad_tokens[0], ZLexerTokenKind::Char, "'ab'");
        expect_token(invalid, bad_tokens[1], ZLexerTokenKind::Identifier, "x");
        EXPECT_TRUE(
            diagnostic_of(bad, ZLexerDiagnosticKind::ErrorInvalidCharLiteral)
                .has_value());
    }

    /**
     * Expect: operators merge in every buffer and across the seam.
     * Should: only the first buffer's operators used to be merged.
     */
    TEST(ZLexer, ConcatMergesOperatorsInEveryBuffer) {
        std::string_view source1 = "a == b >";
        std::string_view source2 = ">= c ^= d";

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        lexer1.scan();
        lexer2.scan();
        lexer1 << std::move(lexer2);

        std::vector<ZLexerTokenKind> kinds;
        for (const auto& t: lexer1.finalize()) kinds.push_back(t.kind);
        using enum ZLexerTokenKind;
        EXPECT_EQ(kinds,
                  (std::vector<ZLexerTokenKind>{
                      Identifier, EqualEqual, Identifier, GreaterGreaterEqual,
                      Identifier, CaretEqual, Identifier, Eof}));
    }

    /**
     * Expect: a literal split inside an escape, or right after a number's
     * prefix, is whole again after the concat, without errors.
     */
    TEST(ZLexer, ConcatResumesEscapesAndNumberPrefixes) {
        std::string_view  source1 = "\"a\\";
        std::string_view  source2 = "\"b\" + 0x";
        std::string_view  source3 = "ff;";
        const std::string whole =
            std::string(source1) + std::string(source2) + std::string(source3);

        ZLexer lexer1(source1);
        ZLexer lexer2(source2, lexer1.get_end_offset());
        ZLexer lexer3(source3, lexer2.get_end_offset());
        lexer1.scan();
        lexer1 << std::move(lexer2) << std::move(lexer3);
        const auto tokens = lexer1.finalize();

        EXPECT_FALSE(lexer1.diagnostics().has_errors());
        ASSERT_EQ(tokens.size(), 5);
        expect_token(whole, tokens[0], ZLexerTokenKind::String, "\"a\\\"b\"");
        expect_token(whole, tokens[2], ZLexerTokenKind::Numeric, "0xff");
    }

    /// Everything a caller sees of a finished lexer, as text.
    static std::string describe(ZLexer& lexer) {
        std::string out;
        for (const auto& t: lexer.finalize()) {
            out += std::to_string(static_cast<int>(t.kind)) + "@" +
                   std::to_string(t.range.begin) + "-" +
                   std::to_string(t.range.end) + "/" + std::to_string(t.flags) +
                   " ";
        }
        std::vector<std::string> errors;
        for (auto& d: diags(lexer).all()) {
            errors.push_back(std::to_string(static_cast<int>(d.kind())) + "@" +
                             std::to_string(d.range().begin) + "-" +
                             std::to_string(d.range().end));
        }
        std::ranges::sort(errors);
        for (const auto& error: errors) out += "\n" + error;
        return out;
    }

    /**
     * Expect: where a source is cut into buffers never shows in the result.
     * Should: tokens, ranges, flags and diagnostics match a single scan, for
     * every cut in two, for equal pieces of every small size, and when the
     * right side is a concatenation itself.
     */
    TEST(ZLexer, ConcatMatchesASingleScanForEveryCut) {
        const std::string_view sources[] = {
            "letter = x; let ter if endif endloop1 a1b2 _ self",
            "0xff 0b102 0o17+1e5 1.5e-3 .5 1. 1..5 a.5 0 007 1else 1e+ 0x;",
            "a>>=b x?&&y !!z ^= :: @: .. ->*>p &>q <<= /= /",
            "a // line == \"x\n#if b /* c **/ d /**/ e /*/ f */ g\n  h // end",
            "\"a\\\"b\\q\" '\\'' 'ab' 'é' \"/*\" '' $ é \"open",
            "x /* never closed *",
        };

        for (const auto source: sources) {
            ZLexerBufferType whole_buffer = source;
            ZLexer           whole(whole_buffer);
            const auto       expected = describe(whole);

            const auto piece = [&](std::size_t begin, std::size_t end) {
                auto   buffer = source.substr(begin, end - begin);
                ZLexer lexer(buffer, begin);
                lexer.scan();
                return lexer;
            };

            for (std::size_t cut = 0; cut <= source.size(); ++cut) {
                auto lexer = piece(0, cut);
                lexer << piece(cut, source.size());
                EXPECT_EQ(describe(lexer), expected)
                    << source.substr(0, cut) << " | " << source.substr(cut);

                const auto middle = (cut + source.size()) / 2;
                auto       left   = piece(0, cut);
                auto       right  = piece(cut, middle);
                right << piece(middle, source.size());
                left << right;
                EXPECT_EQ(describe(left), expected)
                    << source.substr(0, cut) << " | ("
                    << source.substr(cut, middle - cut) << " | "
                    << source.substr(middle) << ")";
            }

            for (std::size_t size = 1; size <= 5; ++size) {
                auto lexer = piece(0, size);
                for (auto at = size; at < source.size(); at += size) {
                    lexer << piece(at, std::min(at + size, source.size()));
                }
                EXPECT_EQ(describe(lexer), expected) << "pieces of " << size;
            }
        }
    }
}  // namespace Z::Zaban::Tests
