#pragma once

#include "macros.h"

#include <vector>
#include <wx/string.h>

/// A basic syntax highlighter for a single line of code, without its context (the lines before it are not known).
///
/// It splits a line into parts and gives each part a style: the keywords of the language, the functions (a word
/// followed by '('), the classes, the variables, the strings, the numbers and the comments. A comment that starts on a
/// previous line is not known.
///
/// The classes and the variables are found from the word that follows them, by the rules of the language:
/// - C++: a word followed by "::" is a class, a word followed by '.' or "->" is a variable
/// - Java: a word followed by '.' or "::" is a class when it starts with an upper case letter (the naming convention of
///   Java), else it is a variable. A word followed by "->" (a lambda parameter) is a variable. In an "import" or a
///   "package" line, a lower case word followed by '.' is a part of a package name, it has no style
/// - Other languages (Python, JavaScript, Rust, PHP, Go, C#, ...): a word followed by "::" is a class. A word
///   followed by '.' is a class when it starts with an upper case letter, else it is a variable. A word followed by
///   "->" is a variable
///
/// Example:
///
///     LineSyntaxStyler styler{"const return this"};
///     for (const auto& part : styler.Split("return this->foo(\"x\"); // done")) {
///         ... // "return": Keyword, "foo": Function, "\"x\"": String, "// done": Comment
///     }
class LineSyntaxStyler
{
public:
    enum class Style {
        Default,
        Keyword,
        Function,
        Class,
        String,
        Number,
        Comment,
        Variable,
    };

    struct Part {
        size_t start = 0; // in characters
        size_t length = 0;
        Style style = Style::Default;
    };

    /// `keywords`: the keywords of the language, separated by white space. The comments are C style ("//" and
    /// "/* */") until SetLanguage() is called
    explicit LineSyntaxStyler(const wxString& keywords = wxEmptyString);

    /// Set the comment syntax of the language, by the name of its CodeLite lexer (for example "c++", "python" or
    /// "lua")
    void SetLanguage(const wxString& lexerName);

    /// The parts of `line`, in order. Together they cover the whole line
    std::vector<Part> Split(const wxString& line) const;

private:
    enum class Language {
        Other,
        Cpp,
        Java,
    };

    /// The style of the word [`start`, `end`) of `line` that is not a keyword, by the text that follows it
    Style WordStyle(const wxString& line, size_t start, size_t end, bool packageLine) const;

    /// The length of the comment marker that starts at `pos`, or 0. `blockEnd` is set to the end marker of a block
    /// comment, and is empty for a line comment
    size_t CommentAt(const wxString& line, size_t pos, wxString& blockEnd) const;

    wxStringSet_t m_keywords;
    std::vector<wxString> m_lineComments{"//"};
    wxString m_blockCommentStart{"/*"};
    wxString m_blockCommentEnd{"*/"};
    Language m_language = Language::Other;
};
