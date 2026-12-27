#include <gtest/gtest.h>

#include <Z/Zaban/AST/Declarations/LetDeclaration.hpp>
#include <Z/Zaban/AST/Expressions/CallAccessExpression.hpp>
#include <Z/Zaban/AST/Expressions/PrimaryExpression.hpp>
#include <Z/Zaban/AST/Statements/DeclarationStatement.hpp>
#include <Z/Zaban/AST/Statements/ExpressionStatement.hpp>
#include <Z/Zaban/Langs/ZLang/ParsedFile.hpp>
#include <Z/Zirsakht/Source/SourceManager.hpp>
#include <string>
#include <string_view>

#include "AstPrinter.hpp"

namespace Z::Zaban::Tests {
    using Zirsakht::Source::SourceManager;
    using Stage = SyntaxDiagnostic::Stage;

    namespace {
        ParsedFile parse(std::string text, FileKind kind = FileKind::Source,
                         MapConfigSource config = {}) {
            SourceManager sources;
            const auto    id = sources.add_memory("test.z", std::move(text));
            return parse_file(id, *sources.get_contents(id), kind, config);
        }

        std::string tree(const ParsedFile& file) {
            return AstPrinter(file.text->text()).module(file.module);
        }

        std::string_view text_at(const ParsedFile&       file,
                                 const SyntaxDiagnostic& diagnostic) {
            return file.text->text().substr(diagnostic.range.begin,
                                            length(diagnostic.range));
        }
    }  // namespace

    TEST(ZLangParsedFile, KeepsTheSourceAndItsText) {
        SourceManager   sources;
        MapConfigSource config;
        (void) sources.add_memory("other.z", "");
        const auto id = sources.add_memory("test.z", "let x = 1;");

        const auto file =
            parse_file(id, *sources.get_contents(id), FileKind::Source, config);

        EXPECT_EQ(file.source, id);
        EXPECT_EQ(file.kind, FileKind::Source);
        EXPECT_EQ(file.text, *sources.get_contents(id));
        EXPECT_EQ(file.module.size(), 1);
        EXPECT_TRUE(file.diagnostics.empty());
        EXPECT_FALSE(file.has_errors());
    }

    TEST(ZLangParsedFile, EmptyFile) {
        const auto file = parse("");

        EXPECT_TRUE(file.module.empty());
        EXPECT_FALSE(file.has_errors());
    }

    /// The source manager is gone by the time the text is read.
    TEST(ZLangParsedFile, TextOfNames) {
        const auto file =
            parse("// \xC3\xA9\nlet total : i32 = add(first, 0x2A);");
        ASSERT_EQ(file.module.size(), 1);

        using Statement = AST::Statements::DeclarationStatement<ZOffsetType>;
        using Let       = AST::Declarations::LetDeclaration<ZOffsetType>;
        using Call      = AST::Expressions::CallAccessExpression<ZOffsetType>;

        const AST::Node<ZOffsetType>& node = *file.module[0];
        const auto* statement = dynamic_cast<const Statement*>(&node);
        ASSERT_NE(statement, nullptr);
        const auto  declaration = statement->get();
        const auto* let         = dynamic_cast<const Let*>(declaration.get());
        ASSERT_NE(let, nullptr);
        EXPECT_EQ(file.text_of(*let->get_identifier()), "total");
        EXPECT_EQ(file.text_of(*let->get_annotation()), "i32");

        const auto  initializer = let->get_initializer();
        const auto* call        = dynamic_cast<const Call*>(initializer.get());
        ASSERT_NE(call, nullptr);
        ASSERT_EQ(call->get_argc(), 2);
        EXPECT_EQ(file.text_of(*call->get_callee()), "add");
        EXPECT_EQ(file.text_of(*call->get_arg_at(0)), "first");
        EXPECT_EQ(file.text_of(**(call->arg_begin() + 1)), "0x2A");
    }

    TEST(ZLangParsedFile, SignatureFile) {
        const std::string text = "pub new : func<T>() : Queue<T>;";

        EXPECT_FALSE(parse(text, FileKind::Signature).has_errors());
        EXPECT_TRUE(parse(text, FileKind::Source).has_errors());
    }

    TEST(ZLangParsedFile, UsesTheConfiguration) {
        const std::string text =
            "#if os == \"linux\"\nlet a = 1;\n#else\nlet b = 2;\n#end\n";

        const auto linux_file =
            parse(text, FileKind::Source, MapConfigSource({{"os", "linux"}}));
        const auto other_file =
            parse(text, FileKind::Source, MapConfigSource({{"os", "macos"}}));

        EXPECT_FALSE(linux_file.has_errors());
        EXPECT_EQ(tree(linux_file), tree(parse("let a = 1;")));
        EXPECT_EQ(tree(other_file), tree(parse("let b = 2;")));
    }

    TEST(ZLangParsedFile, ReportsAnInvalidCharacterOnce) {
        const auto file = parse("let a = $;\nlet b = 2;");

        ASSERT_EQ(file.diagnostics.size(), 1);
        EXPECT_EQ(file.diagnostics[0].stage, Stage::Lexer);
        EXPECT_EQ(text_at(file, file.diagnostics[0]), "$");
        EXPECT_FALSE(file.diagnostics[0].message.empty());
        EXPECT_TRUE(file.has_errors());
        EXPECT_EQ(file.module.size(), 1);  // `let b` is still there
    }

    TEST(ZLangParsedFile, ReportsDirectives) {
        const auto unknown = parse("#if nothing == \"x\"\n#end\n");
        ASSERT_EQ(unknown.diagnostics.size(), 1);
        EXPECT_EQ(unknown.diagnostics[0].stage, Stage::Preprocessor);
        EXPECT_EQ(unknown.diagnostics[0].message,
                  "Unknown configuration name 'nothing'.");

        const auto unmatched = parse("let a = 1;\n#end\n");
        ASSERT_EQ(unmatched.diagnostics.size(), 1);
        EXPECT_EQ(unmatched.diagnostics[0].message, "'#end' without an '#if'.");
        EXPECT_EQ(unmatched.module.size(), 1);
    }

    TEST(ZLangParsedFile, DiagnosticsOfAllStagesAreInSourceOrder) {
        const auto file = parse("let = 1;\n#end\nlet a = $;\nlet = 2;\n");

        ASSERT_EQ(file.diagnostics.size(), 4);
        EXPECT_EQ(file.diagnostics[0].stage, Stage::Parser);
        EXPECT_EQ(file.diagnostics[1].stage, Stage::Preprocessor);
        EXPECT_EQ(file.diagnostics[2].stage, Stage::Lexer);
        EXPECT_EQ(file.diagnostics[3].stage, Stage::Parser);
    }

    TEST(ZLangParsedFile, ErrorAtTheEndHasAPosition) {
        const auto file = parse("let a =");

        ASSERT_EQ(file.diagnostics.size(), 1);
        const auto position =
            file.text->position(file.diagnostics[0].range.begin);
        ASSERT_TRUE(position.has_value());
        EXPECT_EQ(position->line, 1);
    }
}  // namespace Z::Zaban::Tests
