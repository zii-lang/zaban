#include <gtest/gtest.h>

#include <Z/Zaban/Langs/ZLang/Parser.hpp>
#include <Z/Zaban/Langs/ZLang/Preprocessor.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "AstPrinter.hpp"

namespace Z::Zaban::Tests {
    using namespace Z::Zaban::Langs::ZLang;

    namespace {
        using Kind = ZParserDiagnosticKind;

        enum class FileKind { Module, Signature };

        struct Parsed {
            /// The statements that parsed, one S-expression per line.
            std::string       tree;
            std::vector<Kind> errors;
            /// Source text from the first error to the end of its line.
            std::string first_error_at;
        };

        std::vector<ZLexerTokenType> lex(std::string_view source) {
            ZLexer lexer(source);
            lexer.scan();
            auto tokens = lexer.finalize();
            EXPECT_FALSE(lexer.diagnostics().has_errors()) << source;
            return tokens;
        }

        Parsed run(std::string_view source, std::vector<ZLexerTokenType> tokens,
                   FileKind file = FileKind::Module) {
            ZParser    parser{ZTokenStream(std::move(tokens))};
            const auto module = file == FileKind::Module
                                    ? parser.parse()
                                    : parser.parse_signature();

            Parsed out;
            out.tree = AstPrinter(source).module(module);
            for (const auto& d: parser.diagnostics().all()) {
                if (out.errors.empty()) {
                    const auto rest    = source.substr(d.range().begin);
                    out.first_error_at = rest.substr(0, rest.find('\n'));
                }
                out.errors.push_back(d.kind());
            }
            return out;
        }

        Parsed run(std::string_view source, FileKind file = FileKind::Module) {
            return run(source, lex(source), file);
        }

        /// The tree of a source that has to parse without errors.
        std::string tree(std::string_view source,
                         FileKind         file = FileKind::Module) {
            const auto parsed = run(source, file);
            EXPECT_TRUE(parsed.errors.empty())
                << "rejected at: " << parsed.first_error_at;
            return parsed.tree;
        }

        /// Expects exactly one error, of this kind and at this text.
        void expect_error(std::string_view source, Kind kind,
                          std::string_view at,
                          FileKind         file = FileKind::Module) {
            const auto parsed = run(source, file);
            ASSERT_EQ(parsed.errors.size(), 1) << source;
            EXPECT_EQ(parsed.errors[0], kind) << source;
            EXPECT_EQ(parsed.first_error_at, at) << source;
        }
    }  // namespace

    TEST(ZParser, ParseEmptyTokenStream) {
        Z::Zaban::Parse::TokenStream<ZTokenKind, ZOffsetType> token_stream{};
        Z::Zaban::Langs::ZLang::ZParser parser(token_stream);
        Z::Zaban::AST::Module           module = parser.parse();

        ASSERT_EQ(module.size(), 0);
    }

    // ───────────────── Section 1 and 7: literals, operators ─────────────────

    TEST(ZParser, Literals) {
        EXPECT_EQ(
            tree(R"(
            /* block comments do not nest /* */
            let all_kinds = [null, true, false, 0xFF, 1.5e-3, "s\"q", '', 'x',];
            let empty = [];      // element type is inferred
            let nested = [[1], [], [2, 3]];
        )"),
            R"((let all_kinds [null true false 0xFF 1.5e-3 "s\"q" '' 'x']))"
            "\n(let empty [])"
            "\n(let nested [[1] [] [2 3]])");
    }

    TEST(ZParser, BinaryPrecedenceAndAssociativity) {
        // One line per boundary between two neighbouring levels.
        EXPECT_EQ(tree(R"(
            a = b += c ?? d ?? e || f;
            a || b && c || d;
            a && b == c && d;
            x & 1 == 0;
            a | b ^ c & d << e + f * g;
            a - b - c;
            a / b % c * d;
            a << b >> c;
            a + b < c - d;
            -a * b;
        )"),
                  "(= a (+= b (?? c (?? d (|| e f)))))\n"
                  "(|| (|| a (&& b c)) d)\n"
                  "(&& (&& a (== b c)) d)\n"
                  "(== (& x 1) 0)\n"
                  "(| a (^ b (& c (<< d (+ e (* f g))))))\n"
                  "(- (- a b) c)\n"
                  "(* (% (/ a b) c) d)\n"
                  "(>> (<< a b) c)\n"
                  "(< (+ a b) (- c d))\n"
                  "(* (neg a) b)");
    }

    TEST(ZParser, EveryAssignmentOperator) {
        EXPECT_EQ(tree("a = 1; a += 1; a -= 1; a *= 1; a /= 1; a %= 1;"
                       "a &= 1; a |= 1; a ^= 1; a <<= 1; a >>= 1;"
                       "*>p.x = q[0] = 2;"),
                  "(= a 1)\n(+= a 1)\n(-= a 1)\n(*= a 1)\n(/= a 1)\n(%= a 1)\n"
                  "(&= a 1)\n(|= a 1)\n(^= a 1)\n(<<= a 1)\n(>>= a 1)\n"
                  "(= (*> (. p x)) (= (index q 0) 2))");
    }

    TEST(ZParser, ComparisonsDoNotChain) {
        EXPECT_EQ(tree("(a < b) == (c != d) && e >= f && g <= h || i > j;"),
                  "(|| (&& (&& (== (group (< a b)) (group (!= c d))) (>= e f)) "
                  "(<= g h)) (> i j))");

        expect_error("a < b < c;", Kind::ErrorChainedComparison, "< c;");
        expect_error("a == b == c;", Kind::ErrorChainedComparison, "== c;");
        expect_error("a < b == c;", Kind::ErrorChainedComparison, "== c;");
        expect_error("if h when == 1 < 2 => x; endif;",
                     Kind::ErrorChainedComparison, "< 2 => x; endif;");
    }

    TEST(ZParser, PrefixAndPostfix) {
        EXPECT_EQ(tree(R"(
            - - -x;
            ~!*>&>const &>p;
            ++i-- - --j++;
            -a.b[1](2, 3,)++;
            f()()(x)[y].z::w;
            self.n;
            a!!.b?.c?;
        )"),
                  "(neg (neg (neg x)))\n"
                  "(~ (! (*> (&> (const&> p)))))\n"
                  "(- (++ (post-- i)) (-- (post++ j)))\n"
                  "(neg (post++ (call (index (. a b) 1) 2 3)))\n"
                  "(. (index (call (call (call f)) x) y) z)::w\n"
                  "(. self n)\n"
                  "(? (. (? (. (!! a) b)) c))");
    }

    TEST(ZParser, PropagateNextToAnotherOperator) {
        // The lexer emits `?&`, `?|`, `?!` and `!!` as single tokens.
        EXPECT_EQ(tree(R"(
            x?&&y;
            x?||y;
            x?&y|z?|w;
            x?!=y;
            x?!!;
            x? ?? y;
            x!!==y;
            !!flag;
            !!!flag;
            f(!!a, b?);
        )"),
                  "(&& (? x) y)\n"
                  "(|| (? x) y)\n"
                  "(| (| (& (? x) y) (? z)) w)\n"
                  "(!= (? x) y)\n"
                  "(!! (? x))\n"
                  "(?? (? x) y)\n"
                  "(== (!! x) y)\n"
                  "(! (! flag))\n"
                  "(! (! (! flag)))\n"
                  "(call f (! (! a)) (? b))");
    }

    TEST(ZParser, PathsTurbofishAndStructLiterals) {
        EXPECT_EQ(
            tree(R"(
            let p = point::<i32> { x: 1, y: -2, };
            let c = Color::<i32>::Red { a: p.x, b: inner { } };
            let q = geom::Point { x: 0.0, y: 0.0 }.x;
            let n = add::<vec<vec<i32>>>(1, 2) >> 3;
            let m = Q::<i32, u8>::m(a) < b;
            let e = mk::<vec<i32>>==k;
            Show::show(&>x);
        )"),
            "(let p (new point::<i32> {x:1 y:(neg 2)}))\n"
            "(let c (new Color::<i32>::Red {a:(. p x) b:(new inner {})}))\n"
            "(let q (. (new geom::Point {x:0.0 y:0.0}) x))\n"
            "(let n (>> (call add::<vec<vec<i32>>> 1 2) 3))\n"
            "(let m (< (call Q::<i32,u8>::m a) b))\n"
            "(let e (== mk::<vec<i32>> k))\n"
            "(call Show::show (&> x))");
    }

    TEST(ZParser, OnlyATypePathStartsAStructLiteral) {
        expect_error("f(x) { a: 1 };", Kind::ErrorExpectedToken, "{ a: 1 };");
        expect_error("self { a: 1 };", Kind::ErrorExpectedToken, "{ a: 1 };");
        expect_error("(p) { a: 1 };", Kind::ErrorExpectedToken, "{ a: 1 };");
        expect_error("p::<i32>::<u8> { a: 1 };", Kind::ErrorExpectedToken,
                     "{ a: 1 };");
        expect_error("let x = { a: 1 };", Kind::ErrorExpectedExpression,
                     "{ a: 1 };");
        expect_error("let x = p { a };", Kind::ErrorExpectedToken, "};");
    }

    TEST(ZParser, MalformedExpressions) {
        expect_error("let x = ;", Kind::ErrorExpectedExpression, ";");
        expect_error("a + ;", Kind::ErrorExpectedExpression, ";");
        expect_error("f(,);", Kind::ErrorExpectedExpression, ",);");
        expect_error("f(a b);", Kind::ErrorExpectedToken, "b);");
        expect_error("a[];", Kind::ErrorExpectedExpression, "];");
        expect_error("();", Kind::ErrorExpectedExpression, ");");
        expect_error("a.1;", Kind::ErrorExpectedToken, ".1;");
        expect_error("a. b::;", Kind::ErrorExpectedIdentifier, ";");
        expect_error("id::<>(1);", Kind::ErrorEmptyList, ">(1);");
        expect_error("const x;", Kind::ErrorExpectedToken, "x;");
        expect_error("a ? b : c;", Kind::ErrorExpectedToken, "b : c;");
        // `is` is not an expression operator (D-g).
        expect_error("let b = x is None;", Kind::ErrorExpectedToken,
                     "is None;");
        expect_error("@op(a);", Kind::ErrorReservedToken, "@op(a);");
        expect_error("x := 1;", Kind::ErrorExpectedToken, ":= 1;");
    }

    // ───────────────────────── Section 2: statements ─────────────────────────

    TEST(ZParser, Statements) {
        EXPECT_EQ(tree(R"(
            let walk = func(n: u32) {
                label outer:
                loop true => {
                    {}
                    { let n = 1; { n; } }
                    if n == 0 => break outer; endif;
                    if n == 1 => continue outer; else => continue; endif;
                    if n == 2 => goto done; endif;
                    break;
                } endloop;
                label done:
                return;
            };
        )"),
                  "(let walk (func (n:u32) {(label outer) (loop true => {{} "
                  "{(let n 1) {n}} (if (== n 0) => (break outer)) (if (== n 1) "
                  "=> (continue outer) else => (continue)) (if (== n 2) => "
                  "(goto done)) (break)}) (label done) (return)}))");
    }

    TEST(ZParser, MalformedStatements) {
        expect_error("label foo x;", Kind::ErrorExpectedToken, "x;");
        expect_error("goto;", Kind::ErrorExpectedIdentifier, ";");
        expect_error("break 1;", Kind::ErrorExpectedToken, "1;");
        expect_error(";", Kind::ErrorExpectedExpression, ";");
        expect_error("if a => x; endif", Kind::ErrorUnexpectedEndOfFile, "");
        expect_error("let f = func() { x;", Kind::ErrorUnexpectedEndOfFile, "");
        expect_error("return 1", Kind::ErrorUnexpectedEndOfFile, "");
    }

    // ──────────────── Sections 3 to 6: declarations and types ────────────────

    TEST(ZParser, ModuleWithVisibilityAndImports) {
        EXPECT_EQ(tree(R"(
            use std::io;
            use out = std::io::print;
            use geom;

            pub type Buffer = struct {
                private data : *u8,
                private len  : usize = 0,
                cap          : usize = 16 * 4,
            };
            pub let const LIMIT : usize = 16 * 4;
            pub let dist = func(a: const *geom::Point) : f64 { return a.x; };
            pub trait Area<T> { area: func(self: const *T) : f64; };
            let unset : String;
            let inferred;
        )"),
                  "(use std::io)\n"
                  "(use out=std::io::print)\n"
                  "(use geom)\n"
                  "(pub type Buffer (struct {private data:*u8 private "
                  "len:usize=0 cap:usize=(* 16 4)}))\n"
                  "(pub let-const LIMIT:usize (* 16 4))\n"
                  "(pub let dist (func (a:const*geom::Point):f64 {(return (. a "
                  "x))}))\n"
                  "(pub trait Area<T> {(area (self:const*T):f64)})\n"
                  "(let unset:String)\n"
                  "(let inferred)");
    }

    TEST(ZParser, TypeDeclarations) {
        EXPECT_EQ(tree(R"(
            type Opaque;
            type Alias = *i32 -> bool;
            type Unit = struct {};
            type point = struct<T> { x: T, y: T };
            type Level = enum : i8 { Low = -1, Mid, High = 1 << 2, };
            type Never = enum {};
            type color = vari<T : Copy = i32, U> : i32 {
                Red = 0xff0000,
                RGB(T, T, blue: U),
                Named { name: str, alpha: vec<T>, } = 7,
                Path(geom::Point),
                Nothing,
            };
            type option = vari<T> { Some(value: T), None };
        )"),
                  "(type Opaque)\n"
                  "(type Alias (*i32->bool))\n"
                  "(type Unit (struct {}))\n"
                  "(type point (struct<T> {x:T y:T}))\n"
                  "(type Level (enum:i8 {Low=(neg 1) Mid High=(<< 1 2)}))\n"
                  "(type Never (enum {}))\n"
                  "(type color (vari<T:Copy=i32,U>:i32 {Red=0xff0000 RGB(T T "
                  "blue:U) Named{name:str alpha:vec<T>}=7 Path(geom::Point) "
                  "Nothing}))\n"
                  "(type option (vari<T> {Some(value:T) None}))");
    }

    TEST(ZParser, Annotations) {
        EXPECT_EQ(tree(R"(
            let curried : T -> T -> T;
            let grouped : (T -> T) -> T;
            let const_inner : const * *T;
            let inner_const : * const *T;
            let matrix : f32[2][N + 1];
            let ptr_to_array : *i32[8];
            let array_of_ptr : (*i32)[8];
            let nested : map<str, vec<vec<i32>>>=make();
            let assoc : Iterator<Count>::Item -> I::Item;
            let shifted : vec<vec<i32>>= e;
            let ffi : * ..;
        )"),
                  "(let curried:(T->(T->T)))\n"
                  "(let grouped:((T->T)->T))\n"
                  "(let const_inner:const**T)\n"
                  "(let inner_const:*const*T)\n"
                  "(let matrix:f32[2][(+ N 1)])\n"
                  "(let ptr_to_array:*i32[8])\n"
                  "(let array_of_ptr:(*i32)[8])\n"
                  "(let nested:map<str,vec<vec<i32>>> (call make))\n"
                  "(let assoc:(Iterator<Count>::Item->I::Item))\n"
                  "(let shifted:vec<vec<i32>> e)\n"
                  "(let ffi:*..)");
    }

    TEST(ZParser, TraitsAndEnforce) {
        EXPECT_EQ(tree(R"(
            trait Copy<T> {};
            trait From<T, S> { from: func(x: S) : T; };
            trait Iterator<T> {
                type Item;
                type Key : Show + Eq;
                next: func(self: *T) : option<Item>;
                reset: func(self: *T);
            };
            enforce<T : Copy + Clone, U> Copy for result<T, U> {};
            enforce<T> Copy for *T {};
            enforce From<u8, vec<u8>> for i32 {
                from: func(x: u8) : i32 { return x; };
            };
            enforce Iterator for Count {
                type Item = u32;
                next: func(self: *Count) : option<u32> {
                    if self.n < self.end => {
                        self.n += 1;
                        return Some(self.n - 1);
                    } endif;
                    return None;
                };
                reset: func(self) { self.n = 0; };
            };
        )"),
                  "(trait Copy<T> {})\n"
                  "(trait From<T,S> {(from (x:S):T)})\n"
                  "(trait Iterator<T> {(type Item) (type Key:Show+Eq) (next "
                  "(self:*T):option<Item>) (reset (self:*T))})\n"
                  "(enforce<T:Copy+Clone,U> Copy for result<T,U> {})\n"
                  "(enforce<T> Copy for *T {})\n"
                  "(enforce From<u8,vec<u8>> for i32 {(from (x:u8):i32 "
                  "{(return x)})})\n"
                  "(enforce Iterator for Count {(type Item = u32) (next "
                  "(self:*Count):option<u32> {(if (< (. self n) (. self end)) "
                  "=> {(+= (. self n) 1) (return (call Some (- (. self n) "
                  "1)))}) (return None)}) (reset (self) {(= (. self n) 0)})})");
    }

    TEST(ZParser, FunctionsAndGenerics) {
        EXPECT_EQ(tree(R"(
            let sum = func<T : Copy + From<vec<u8>>, U = vec<i32>>(a: T, b,)
                : T -> U { return a + b; };
            let printf = func(fmt: *u8, ..rest) {};
            func() {}();
            let higher = func(f: (i32 -> i32), g: ..) : i32[2] {
                return func(x) { return f(g(x)); };
            };
        )"),
                  "(let sum (func<T:Copy+From<vec<u8>>,U=vec<i32>> (a:T "
                  "b):(T->U) {(return (+ a b))}))\n"
                  "(let printf (func (fmt:*u8 ..rest) {}))\n"
                  "(call (func () {}))\n"
                  "(let higher (func (f:(i32->i32) g:..):i32[2] {(return (func "
                  "(x) {(return (call f (call g x)))}))}))");
    }

    TEST(ZParser, SignatureFile) {
        EXPECT_EQ(tree(R"(
            use std::io;
            pub type Queue = struct<T>;
            pub type Tree = vari<K : Ord, V>;
            pub type Color = enum;
            pub type Handle;
            pub type Shown = struct { x: i32 };
            pub type Tagged = enum : u8 { A };
            pub trait Area<T> { area: func(self: const *T) : f64; };
            enforce<T> Drop for Queue<T>;
            enforce<T> Iterator for Queue<T> { type Item = T; };
            pub new  : func<T>() : Queue<T>;
            pub push : func<T>(q: *Queue<T>, x: T);
        )",
                       FileKind::Signature),
                  "(use std::io)\n"
                  "(pub type Queue (struct<T>))\n"
                  "(pub type Tree (vari<K:Ord,V>))\n"
                  "(pub type Color (enum))\n"
                  "(pub type Handle)\n"
                  "(pub type Shown (struct {x:i32}))\n"
                  "(pub type Tagged (enum:u8 {A}))\n"
                  "(pub trait Area<T> {(area (self:const*T):f64)})\n"
                  "(enforce<T> Drop for Queue<T> {})\n"
                  "(enforce<T> Iterator for Queue<T> {(type Item = T)})\n"
                  "(pub sig new<T> ():Queue<T>)\n"
                  "(pub sig push<T> (q:*Queue<T> x:T))");
    }

    TEST(ZParser, SignatureFileHoldsNoBodies) {
        const auto sig = FileKind::Signature;
        expect_error("type T;", Kind::ErrorExpectedDeclaration, "type T;", sig);
        expect_error("pub let x = 1;", Kind::ErrorExpectedDeclaration,
                     "let x = 1;", sig);
        expect_error("pub f : func() { };", Kind::ErrorExpectedToken, "{ };",
                     sig);
        expect_error("enforce Add for i32 { add: func() {}; };",
                     Kind::ErrorExpectedToken, "add: func() {}; };", sig);
        // The abstract forms belong to signature files only.
        expect_error("type Q = struct<T>;", Kind::ErrorExpectedToken, ";");
        expect_error("type Q = enum;", Kind::ErrorExpectedToken, ";");
        expect_error("enforce Drop for Q;", Kind::ErrorExpectedToken, ";");
    }

    TEST(ZParser, MalformedDeclarations) {
        expect_error("let 1 = 2;", Kind::ErrorExpectedIdentifier, "1 = 2;");
        expect_error("let self = 2;", Kind::ErrorExpectedIdentifier,
                     "self = 2;");
        expect_error("pub use std::io;", Kind::ErrorPubNotAllowed,
                     "use std::io;");
        expect_error("pub enforce Copy for T {};", Kind::ErrorPubNotAllowed,
                     "enforce Copy for T {};");
        expect_error("pub x;", Kind::ErrorExpectedDeclaration, "x;");
        expect_error("use std::;", Kind::ErrorExpectedIdentifier, ";");
        expect_error("trait Add<T : Copy> {};", Kind::ErrorTraitParameterBound,
                     ": Copy> {};");
        expect_error("trait Add {};", Kind::ErrorExpectedToken, "{};");
        expect_error("trait Add<T,> {};", Kind::ErrorExpectedIdentifier,
                     "> {};");
        expect_error("trait A<T> { f: func() {}; };", Kind::ErrorExpectedToken,
                     "{}; };");
        expect_error("trait A<T> { f: func<U>(); };",
                     Kind::ErrorUnexpectedGenerics, "<U>(); };");
        expect_error("enforce A for T { f: func(); };",
                     Kind::ErrorExpectedToken, "; };");
        expect_error("enforce A for T { type Item; };",
                     Kind::ErrorExpectedToken, "; };");
        expect_error("let f = func(a = 1) {};", Kind::ErrorDefaultParameter,
                     "= 1) {};");
        expect_error("let f = func { };", Kind::ErrorExpectedToken, "{ };");
        expect_error("let f = func() x;", Kind::ErrorExpectedToken, "x;");
        expect_error("let f = func<>() {};", Kind::ErrorEmptyList, ">() {};");
    }

    TEST(ZParser, MalformedTypes) {
        expect_error("let p : struct { x: i32 };", Kind::ErrorAnonymousType,
                     "struct { x: i32 };");
        expect_error("type P = *vari { A };", Kind::ErrorAnonymousType,
                     "vari { A };");
        expect_error("let a : i32[];", Kind::ErrorMissingArraySize, "];");
        expect_error("let a : \"i32\";", Kind::ErrorExpectedType, "\"i32\";");
        expect_error("let a : () = 1;", Kind::ErrorExpectedType, ") = 1;");
        expect_error("let a : const i32;", Kind::ErrorExpectedToken, "i32;");
        expect_error("let a : T -> ;", Kind::ErrorExpectedType, ";");
        expect_error("let a : vec<>;", Kind::ErrorEmptyList, ">;");
        expect_error("type P = struct { x };", Kind::ErrorExpectedToken, "};");
        expect_error("type P = struct { ..x };", Kind::ErrorExpectedIdentifier,
                     "..x };");
        expect_error("type E = enum<T> { A };", Kind::ErrorUnexpectedGenerics,
                     "<T> { A };");
        expect_error("type E = enum { A(i32) };", Kind::ErrorExpectedToken,
                     "(i32) };");
        expect_error("type V = vari { A() };", Kind::ErrorEmptyList, ") };");
        expect_error("type V = vari { A { u32 } };", Kind::ErrorExpectedToken,
                     "} };");
    }

    // ───────────────── Sections 8 and 8a: if, loop, patterns ─────────────────

    TEST(ZParser, ShortForms) {
        EXPECT_EQ(tree(R"(
            if a => x; endif;
            if a < b && c => { x; } else => y; endif;
            loop it.next() is Some(x) => push(x); endloop;
            if find(xs, k)? is Some(i) => hit(i); else => miss(); endif;
            let v = if a => 1; else => if b => 2; else => 3; endif; endif + 1;
        )"),
                  "(if a => x)\n"
                  "(if (&& (< a b) c) => {x} else => y)\n"
                  "(loop (call (. it next)) is Some(x) => (call push x))\n"
                  "(if (? (call find xs k)) is Some(i) => (call hit i) else => "
                  "(call miss))\n"
                  "(let v (+ (if a => 1 else => (if b => 2 else => 3)) 1))");
    }

    TEST(ZParser, FullForms) {
        EXPECT_EQ(tree(R"(
            if a, b + 1, c()
                when == 1 and > 2 or != 3 => x;
                when all <= y | 1 => y;
                when >= 0 => z;
                else => w;
            endif;
            if when a == b => x; when a < b => y; endif;
            loop n when all < 10 => n += 1; else => stop(); endloop;
        )"),
                  "(if [a (+ b 1) (call c)] (when (or (and (_ == 1) (_ > 2)) "
                  "(_ != 3)) => x) (when-all (_ <= (| y 1)) => y) (when (_ >= "
                  "0) => z) else => w)\n"
                  "(if (when (== a b) => x) (when (< a b) => y))\n"
                  "(loop [n] (when-all (_ < 10) => (+= n 1)) else => (call "
                  "stop))");
    }

    TEST(ZParser, FunctionConditions) {
        EXPECT_EQ(tree(R"(
            if a, b
                when [] add == 24 and [10, a] f => x;
                when [f(b), [1]] g > 1 << 2 or == 3 => y;
            endif;
        )"),
                  "(if [a b] (when (and (all-headers add == 24) ([10 a] f)) => "
                  "x) (when (or ([(call f b) [1]] g > (<< 1 2)) (_ == 3)) => "
                  "y))");
    }

    TEST(ZParser, GroupedConditionOrExpression) {
        // D-b and D-c: only the token after `)` tells which one it is.
        EXPECT_EQ(tree(R"(
            if h
                when (a) => x;
                when (a + 1) == 2 => x;
                when ((a + 1)) * 2 == 2 and b => x;
                when (== 1 or == 2) and (a or (b and is None)) => x;
                when (f)(1).ok => x;
                when (a)? is Some(v) => x;
                when ([1, 2] == a) => x;
                when ([1, 2][0] + 1) == a => x;
                when ([a] f or b) => x;
                when (a < b) and (c) => x;
            endif;
        )"),
                  "(if [h] (when <a> => x)"
                  " (when (== (group (+ a 1)) 2) => x)"
                  " (when (and (== (* (group (group (+ a 1))) 2) 2) b) => x)"
                  " (when (and <(or (_ == 1) (_ == 2))> <(or a <(and b (_ is "
                  "None))>)>) => x)"
                  " (when (. (call (group f) 1) ok) => x)"
                  " (when ((? (group a)) is Some(v)) => x)"
                  " (when <(== [1 2] a)> => x)"
                  " (when (== (group (+ (index [1 2] 0) 1)) a) => x)"
                  " (when <(or ([a] f) b)> => x)"
                  " (when (and <(< a b)> <c>) => x))");
    }

    TEST(ZParser, Patterns) {
        EXPECT_EQ(tree(R"(
            if r
                when is Ok(Some(-1)) => a;
                when is Color::Red { a, b: Some(_), } => b;
                when is None and is "s" or is 'c' => c;
                when a + 1 is null => d;
                when is geom::Shape::Empty => e;
                when is Pair(true, 0x1F,) => f;
                when is Unit() or is Rec {} => g;
            endif;
        )"),
                  "(if [r] (when (_ is Ok(Some(-1))) => a)"
                  " (when (_ is Color::Red{a b:Some(_)}) => b)"
                  " (when (or (and (_ is None) (_ is \"s\")) (_ is 'c')) => c)"
                  " (when ((+ a 1) is null) => d)"
                  " (when (_ is geom::Shape::Empty) => e)"
                  " (when (_ is Pair(true 0x1F)) => f)"
                  " (when (or (_ is Unit()) (_ is Rec{})) => g))");
    }

    TEST(ZParser, MalformedConditionals) {
        expect_error("if else => x; endif;", Kind::ErrorMissingWhen,
                     "else => x; endif;");
        expect_error("if a, b else => x; endif;", Kind::ErrorMissingWhen,
                     "else => x; endif;");
        expect_error("loop endloop;", Kind::ErrorMissingWhen, "endloop;");
        expect_error("if a, when b => x; endif;", Kind::ErrorExpectedExpression,
                     "when b => x; endif;");
        expect_error("if a => x; endloop;", Kind::ErrorExpectedToken,
                     "endloop;");
        expect_error("if a => x; else => y; when b => z; endif;",
                     Kind::ErrorExpectedToken, "when b => z; endif;");
        expect_error("if when [1, 2] == x => y; endif;",
                     Kind::ErrorArrayInCondition, "== x => y; endif;");
        expect_error("if when [a,] f => y; endif;",
                     Kind::ErrorExpectedExpression, "f => y; endif;");
        expect_error("if when a or => y; endif;", Kind::ErrorExpectedExpression,
                     "=> y; endif;");
        expect_error("if when (a and b) == c => y; endif;",
                     Kind::ErrorExpectedToken, "== c => y; endif;");
        expect_error("if h when == 1 && b => y; endif;",
                     Kind::ErrorExpectedToken, "&& b => y; endif;");
        expect_error("if a is -x => y; endif;", Kind::ErrorExpectedPattern,
                     "x => y; endif;");
        expect_error("if a is 1 + 2 => y; endif;", Kind::ErrorExpectedToken,
                     "+ 2 => y; endif;");
    }

    // ──────────────────────── Preprocessor, recovery ────────────────────────

    TEST(ZParser, SkipsDirectivesAndDeadBranches) {
        std::string_view source = R"(
            #if os == "linux"
            let sep = '/';
            #else
            let sep = this is not Z at all;
            #end
            let after = 1;
        )";

        MapConfigSource config({{"os", "linux"}});
        ZPreprocessor   preprocessor(source);
        preprocessor.set_config_source(config);
        const auto parsed = run(source, preprocessor.process(lex(source)));

        EXPECT_TRUE(parsed.errors.empty()) << parsed.first_error_at;
        EXPECT_EQ(parsed.tree, "(let sep '/')\n(let after 1)");
    }

    TEST(ZParser, RecoversAfterEachBrokenStatement) {
        const auto parsed = run(R"(
            let ok1 = 1;
            let = 2;
            type P = struct { x i32, y: i32 };
            let f = func() {
                good();
                bad bad;
                if a => { broken broken; fine(); } endif;
                if a => worse worse; else => ok(); endif;
                also_good();
            };
            }
            let ok2 = 2;
        )");

        EXPECT_EQ(parsed.errors.size(), 6);
        EXPECT_EQ(parsed.tree,
                  "(let ok1 1)\n"
                  "(let f (func () {(call good) (if a => {(call fine)}) (call "
                  "also_good)}))\n"
                  "(let ok2 2)");
    }

    TEST(ZParser, ResumesAtTheNextStatementWhenTheEndIsMissing) {
        const auto parsed = run(R"(
            let a = 1
            let b = 2;
            use std::io
            pub type P = struct { x: i32 }
            trait Show<T> { bad; type Item; }
            enforce<T> Show for *T {};
            let f = func() {
                x = 1
                return x;
                if a => y;
                let c = 3;
                g()
                label out:
                loop z => broken broken; else => break; endloop;
                last();
            };
            pub enforce Copy for P {};
        )");

        EXPECT_EQ(parsed.errors.size(), 9);
        EXPECT_EQ(parsed.tree,
                  "(let b 2)\n"
                  "(enforce<T> Show for *T {})\n"
                  "(let f (func () {(return x) (let c 3) (label out) (call "
                  "last)}))\n"
                  "(enforce Copy for P {})");
    }

    TEST(ZParser, AMisplacedKeywordIsOneError) {
        expect_error("let type = 1;", Kind::ErrorExpectedIdentifier,
                     "type = 1;");
        expect_error("let return = 1;", Kind::ErrorExpectedIdentifier,
                     "return = 1;");
        expect_error("f(use);", Kind::ErrorExpectedExpression, "use);");
        expect_error("use(x);", Kind::ErrorExpectedIdentifier, "(x);");
        expect_error("trait let<T> {};", Kind::ErrorExpectedIdentifier,
                     "let<T> {};");
    }

    TEST(ZParser, SignatureFileResumesAtTheNextItem) {
        const auto parsed = run(R"(
            pub f : func()
            pub type Q = struct<T>
            enforce Drop for Q;
            type hidden;
            pub g : func();
        )",
                                FileKind::Signature);

        EXPECT_EQ(parsed.errors.size(), 3);
        EXPECT_EQ(parsed.tree,
                  "(enforce Drop for Q {})\n"
                  "(pub sig g ())");
    }

    TEST(ZParser, DeepNestingIsAnErrorNotACrash) {
        const auto repeat = [](std::string_view text, std::size_t count) {
            std::string out;
            for (std::size_t i = 0; i < count; ++i) out += text;
            return out;
        };
        constexpr std::size_t DEEP = 20000;

        const std::string sources[] = {
            repeat("(", DEEP),
            repeat("[", DEEP),
            repeat("{", DEEP),
            repeat("- ", DEEP) + "x;",
            repeat("a = ", DEEP) + "x;",
            repeat("a ?? ", DEEP) + "x;",
            repeat("if a => ", DEEP),
            repeat("func() { return ", DEEP),
            "let x : " + repeat("* ", DEEP) + "T;",
            "let x : " + repeat("vec<", DEEP),
            "let x : " + repeat("T -> ", DEEP) + "T;",
            "if when " + repeat("(", DEEP),
            "if a is " + repeat("Some(", DEEP),
        };
        for (const auto& source: sources) {
            const auto parsed = run(source);
            ASSERT_EQ(parsed.errors.size(), 1) << source.substr(0, 40);
            EXPECT_EQ(parsed.errors[0], Kind::ErrorNestingTooDeep);
        }

        // Real code stays far below the limit.
        EXPECT_FALSE(
            tree(repeat("(", 50) + "x" + repeat(")", 50) + ";").empty());
    }

    // ───────────────────────── A complete program ─────────────────────────

    static constexpr std::string_view PROGRAM = R"(
        use std::io;
        type Shape = vari { Circle { r: f64 }, Square(f64), Empty };
        type boom = struct { code: i32, note: str = "none" };

        trait Area<T> { type Unit : Show; area: func(self: const *T) : f64; };
        enforce Area for Shape {
            type Unit = f64;
            area: func(self: const *Shape) : f64 {
                return if *>self
                    when is Shape::Circle { r } => 3.14 * r * r;
                    when is Shape::Square(s)    => s * s;
                    else => 0.0;
                endif;
            };
        };
        enforce Show for boom {
            show: func(self: const *boom) : String {
                return String::from("negative");
            };
        };

        let checked = func(n: i32) : result<i32, boom> {
            if n < 0 => return Err(boom { code: n }); endif;
            return Ok(n);
        };
        let total = func<I : Iterator>(it: I, limit: u32) : result<i32, boom> {
            let sum : i32;
            label next:
            loop it.next() is Some(x) => {
                if x, sum
                    when all == 0 => continue next;
                    when (> 100 or == -1) and < 1 << 10 => break next;
                    when [x, limit] too_big == true => goto end;
                    else => sum += checked(x)?;
                endif;
            } endloop;
            label end:
            return Ok(sum & 0xFF ^ 1);
        };

        let shapes : Shape[2] = [Shape::Square(2.), Shape::Circle { r: .5e1 }];
        let n = total::<Count<vec<i32>>>(count, 10)!! + (find(shapes) ?? 0);
        io::print(const &>shapes[0], n);
    )";

    TEST(ZParser, CompleteProgram) {
        const auto parsed = run(PROGRAM);
        EXPECT_TRUE(parsed.errors.empty()) << parsed.first_error_at;
        EXPECT_NE(
            parsed.tree.find(
                "(when (and <(or (_ > 100) (_ == (neg 1)))> (_ < (<< 1 10))) "
                "=> (break next))"),
            std::string::npos);
        EXPECT_NE(parsed.tree.find(
                      "(let n (+ (!! (call total::<Count<vec<i32>>> count 10)) "
                      "(group (?? (call find shapes) 0))))"),
                  std::string::npos);
    }

    /**
     * Expect: no broken input crashes or hangs the parser.
     * Should: cut the program after every token, drop every token once, and
     * double every token once. The printer still checks what did parse.
     */
    TEST(ZParser, SurvivesBrokenVersionsOfAProgram) {
        const auto tokens = lex(PROGRAM);
        const auto eof    = tokens.back();

        for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
            const auto at = tokens.begin() + static_cast<std::ptrdiff_t>(i);

            std::vector<ZLexerTokenType> cut(tokens.begin(), at);
            cut.push_back(eof);
            run(PROGRAM, cut);

            // A signature file accepts almost none of this.
            run(PROGRAM, cut, FileKind::Signature);

            std::vector<ZLexerTokenType> dropped(tokens.begin(), at);
            dropped.insert(dropped.end(), at + 1, tokens.end());
            run(PROGRAM, dropped);

            std::vector<ZLexerTokenType> doubled(tokens.begin(), at + 1);
            doubled.insert(doubled.end(), at, tokens.end());
            run(PROGRAM, doubled);
        }
    }
}  // namespace Z::Zaban::Tests
