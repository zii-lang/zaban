# Zaban

Zaban is the syntax library of the [Z programming language](https://github.com/zii-lang).
It turns source text into tokens and an abstract syntax tree (AST), for use by
the Z compiler, language server, formatter and other tools.

The lexer, preprocessor and parser cover the whole Z grammar, including `.zi`
signature files. They live in the `Z::Zaban::Langs::ZLang` namespace.

Zaban only deals with syntax. Name resolution, type checking and ownership
checking are not part of it, so a program that parses may still be invalid.

## The Z language

The [design repository](https://github.com/zii-lang/design) is the source of
truth for Z. Start with the
[grammar](https://zii-lang.github.io/design/docs/language/grammar). If the
grammar and this parser disagree, the parser is wrong.

```z
type shape = vari {
    Circle(i32),
    Rect { w: i32, h: i32 },
};

let area = func(s: shape) : i32 {
    if s
        when is shape::Circle(r)      => return 3 * r * r;
        when is shape::Rect { w, h }  => return w * h;
    endif;
};
```

## Building

You need:

- CMake 3.20 or newer, and Ninja
- a compiler with C++26 support
- network access on the first configure, which downloads
  [Zirsakht](https://github.com/zii-lang/zirsakht) (and GoogleTest for the
  tests, if it isn't installed)

```sh
make          # debug build, in build/x64/debug
make test     # build and run the tests
```

To pick another preset from `CMakePresets.json`:

```sh
make PRESET=x64-release
make test TEST_PRESET=x64-release-test
```

| CMake option | Default | Meaning |
|---|---|---|
| `ZABAN_BUILD_SHARED` | `ON` | Build the shared library |
| `ZABAN_BUILD_STATIC` | `ON` | Build the static library |
| `ZABAN_TESTS` | `OFF` | Build the tests (the `*-test` presets turn it on) |
| `ZABAN_WARNINGS_AS_ERRORS` | `OFF` | Treat warnings as errors |

## Using it

Add Zaban to a CMake project and link `zaban::static` or `zaban::shared`:

```cmake
include(FetchContent)
FetchContent_Declare(zaban
    GIT_REPOSITORY https://github.com/zii-lang/zaban.git
    GIT_TAG main
)
FetchContent_MakeAvailable(zaban)

target_link_libraries(my_tool PRIVATE zaban::static)
```

`parse_file` runs the lexer, the preprocessor and the parser on one file. The
text comes from Zirsakht's source manager, which loads files or takes a string:

```cpp
#include <Z/Zaban/Langs/ZLang/ParsedFile.hpp>
#include <Z/Zirsakht/Source/SourceManager.hpp>
#include <iostream>

using namespace Z::Zaban::Langs::ZLang;

int main() {
    Z::Zirsakht::Source::SourceManager sources;
    const auto id = sources.add_memory("example.z", R"(
        #if os == "linux"
        let sep = '/';
        #else
        let sep = '\\';
        #end
        let add = func(a: i32, b: i32) : i32 { return a + b; };
    )");

    // The values that `#if` conditions can test.
    MapConfigSource config({{"os", "linux"}});

    const auto file =
        parse_file(id, *sources.get_contents(id), FileKind::Source, config);
    for (const auto& diagnostic: file.diagnostics) {
        const auto position = file.text->position(diagnostic.range.begin);
        std::cerr << position->line << ':' << position->column << ": "
                  << diagnostic.message << '\n';
    }

    std::cout << file.module.size() << " statements\n";  // 2 statements
}
```

The nodes do not store names or the spelling of literals. `file.text_of(node)`
returns the source text of a node.

After a syntax error, the parser skips to the next statement and carries on, so
one run can report several errors. The module then holds only the statements
that parsed. For a `.zi` signature file, pass
`FileKind::Signature`.

## Layout

| Path | Contents |
|---|---|
| `include/Z/Zaban/{Lex,PreProcess,Parse,AST}` | Generic building blocks for lexing, preprocessing, parsing and the AST |
| `include/Z/Zaban/Langs/ZLang` | Public headers for Z |
| `lib/Z/Zaban/Langs/ZLang` | Implementation |
| `tests/` | GoogleTest suites |
| `docs/` | The Jekyll site and blog posts |

## Contributing

- Run `make test` and `make format` before you send a change.
- A change to Z's syntax starts in the design repository. The parser follows it.

## License

[MIT](LICENSE)
