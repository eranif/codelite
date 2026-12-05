#pragma once

#include "CTags.hpp"
#include "JSON.h"
#include "clModuleLogger.hpp"
#include "codelite_exports.h"

#include <optional>
#include <vector>

// Helper macros to be used outside of this library
#define LSP_LOG (LSP::GetLogHandle())

#define LSP_DEBUG() LOG_DEBUG(LSP_LOG)
#define LSP_TRACE() LOG_TRACE(LSP_LOG)
#define LSP_ERROR() LOG_ERROR(LSP_LOG)
#define LSP_WARNING() LOG_WARNING(LSP_LOG)
#define LSP_SYSTEM() LOG_SYSTEM(LSP_LOG)

namespace LSP
{
enum eSymbolKind {
    kSK_File = 1,
    kSK_Module = 2,
    kSK_Namespace = 3,
    kSK_Package = 4,
    kSK_Class = 5,
    kSK_Method = 6,
    kSK_Property = 7,
    kSK_Field = 8,
    kSK_Constructor = 9,
    kSK_Enum = 10,
    kSK_Interface = 11,
    kSK_Function = 12,
    kSK_Variable = 13,
    kSK_Constant = 14,
    kSK_String = 15,
    kSK_Number = 16,
    kSK_Boolean = 17,
    kSK_Array = 18,
    kSK_Object = 19,
    kSK_Key = 20,
    kSK_Null = 21,
    kSK_EnumMember = 22,
    kSK_Struct = 23,
    kSK_Event = 24,
    kSK_Operator = 25,
    kSK_TypeParameter = 26,
};

class WXDLLIMPEXP_CL URI
{
    wxString m_path;
    wxString m_uri;

private:
    URI(const wxString& str) = delete;
    URI& operator=(const wxString& str) = delete;

public:
    URI() = default;
    ~URI() = default;
    bool operator==(const URI&) const = default;

    static void FromString(const wxString& str, URI* o);

    const wxString& GetPath() const;
    const wxString& GetUrl() const;
};

//===----------------------------------------------------------------------------------
// Position
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL Position
{
    int m_line = wxNOT_FOUND;
    int m_character = wxNOT_FOUND;

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    Position(int line, int col)
        : m_line(line)
        , m_character(col)
    {
    }
    Position() = default;
    ~Position() = default;
    bool operator==(const Position& rhs) const = default;
    auto operator<=>(const Position& rhs) const = default;

    Position& SetCharacter(int character)
    {
        this->m_character = character;
        return *this;
    }
    Position& SetLine(int line)
    {
        this->m_line = line;
        return *this;
    }
    int GetCharacter() const { return m_character; }
    int GetLine() const { return m_line; }
    bool IsOk() const { return m_line != wxNOT_FOUND && m_character != wxNOT_FOUND; }
};

//===----------------------------------------------------------------------------------
// Range
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL Range
{
    Position m_start;
    Position m_end;

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    Range(const Position& start, const Position& end)
        : m_start(start)
        , m_end(end)
    {
    }
    Range() = default;
    ~Range() = default;

    bool operator==(const Range&) const = default;

    Range& SetEnd(const Position& end)
    {
        this->m_end = end;
        return *this;
    }
    Range& SetStart(const Position& start)
    {
        this->m_start = start;
        return *this;
    }
    const Position& GetEnd() const { return m_end; }
    const Position& GetStart() const { return m_start; }
    bool IsOk() const { return m_start.IsOk() && m_end.IsOk(); }
};

//===----------------------------------------------------------------------------------
// TextDocumentContentChangeEvent
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL TextDocumentContentChangeEvent
{
    wxString m_text;
    Range m_range; // Optional

public:
    nlohmann::json ToJSON() const;
    void FromJSON(const JSONItem& json);

    TextDocumentContentChangeEvent() = default;
    TextDocumentContentChangeEvent(const wxString& text)
        : m_text(text)
    {
    }
    ~TextDocumentContentChangeEvent() = default;

    bool operator==(const TextDocumentContentChangeEvent&) const = default;

    TextDocumentContentChangeEvent& SetText(const wxString& text);
    const wxString& GetText() const { return m_text; }
    const Range& GetRange() const { return m_range; }
    void SetRange(const Range& range) { m_range = range; }
};

//===----------------------------------------------------------------------------------
// TextDocumentIdentifier
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL TextDocumentIdentifier
{
    URI m_filename;

public:
    nlohmann::json ToJSON() const;
    void FromJSON(const JSONItem& json);

    TextDocumentIdentifier() = default;
    TextDocumentIdentifier(const wxString& filename) { URI::FromString(filename, &m_filename); }

    ~TextDocumentIdentifier() = default;
    bool operator==(const TextDocumentIdentifier&) const = default;

    TextDocumentIdentifier& SetFilename(const wxString& filename)
    {
        URI::FromString(filename, &m_filename);
        return *this;
    }
    const wxString& GetPath() const { return m_filename.GetPath(); }
    const wxString& GetPathAsURI() const { return m_filename.GetUrl(); }
};

//===----------------------------------------------------------------------------------
// VersionedTextDocumentIdentifier
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL VersionedTextDocumentIdentifier : public TextDocumentIdentifier
{
    int m_version = 1;

public:
    nlohmann::json ToJSON() const;
    void FromJSON(const JSONItem& json);

    VersionedTextDocumentIdentifier() = default;
    VersionedTextDocumentIdentifier(int version)
        : m_version(version)
    {
    }
    ~VersionedTextDocumentIdentifier() = default;
    bool operator==(const VersionedTextDocumentIdentifier&) const = default;

    VersionedTextDocumentIdentifier& SetVersion(int version)
    {
        this->m_version = version;
        return *this;
    }
    int GetVersion() const { return m_version; }
};

//===----------------------------------------------------------------------------------
// TextEdit
//===----------------------------------------------------------------------------------

class WXDLLIMPEXP_CL TextEdit
{
    Range m_range;
    wxString m_newText;

public:
    TextEdit() = default;
    ~TextEdit() = default;
    bool operator==(const TextEdit&) const = default;
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    void SetNewText(const wxString& newText) { this->m_newText = newText; }
    void SetRange(const Range& range) { this->m_range = range; }
    const wxString& GetNewText() const { return m_newText; }
    const Range& GetRange() const { return m_range; }
    bool IsOk() const { return m_range.IsOk(); }
};

class WXDLLIMPEXP_CL Location
{
    URI m_uri;
    Range m_range;
    wxString m_pattern;
    wxString m_name;

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    Location(const wxString& uri, const Range& range)
        : m_range(range)
    {
        URI::FromString(uri, &m_uri);
    }

    Location() = default;
    ~Location() = default;
    bool operator==(const Location&) const = default;
    Location& SetRange(const Range& range)
    {
        this->m_range = range;
        return *this;
    }
    Location& SetPath(const wxString& path)
    {
        URI::FromString(path, &m_uri);
        return *this;
    }

    const Range& GetRange() const { return m_range; }
    const wxString& GetPathAsURI() const { return m_uri.GetUrl(); }
    const wxString& GetPath() const { return m_uri.GetPath(); }
    void SetPattern(const wxString& pattern) { this->m_pattern = pattern; }
    const wxString& GetPattern() const { return m_pattern; }
    void SetName(const wxString& name) { this->m_name = name; }
    const wxString& GetName() const { return m_name; }
};

//===----------------------------------------------------------------------------------
// DocumentLink
//===----------------------------------------------------------------------------------
/// A range in a document that links to a file or a web page (`textDocument/documentLink`)
class WXDLLIMPEXP_CL DocumentLink
{
    Range m_range;
    wxString m_target;

public:
    DocumentLink() = default;
    ~DocumentLink() = default;
    bool operator==(const DocumentLink&) const = default;
    void FromJSON(const JSONItem& json);

    const Range& GetRange() const { return m_range; }
    /// the target URI, as sent by the server
    const wxString& GetTarget() const { return m_target; }
    /// a link without a target needs `documentLink/resolve`, which is not supported
    bool IsOk() const { return m_range.IsOk() && !m_target.empty(); }
    /// true if `pos` is inside the link (the end is included, so the caret right after the link matches)
    bool Contains(const Position& pos) const { return m_range.GetStart() <= pos && pos <= m_range.GetEnd(); }
};

//===----------------------------------------------------------------------------------
// TextDocumentItem
//===----------------------------------------------------------------------------------
class WXDLLIMPEXP_CL TextDocumentItem
{
    URI m_uri;
    wxString m_languageId;
    wxString m_text;
    int m_version = 1;

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    TextDocumentItem(const wxString& uri, const wxString& langId, const wxString& text, int version = 1)
        : m_languageId(langId)
        , m_text(text)
        , m_version(version)
    {
        URI::FromString(uri, &m_uri);
    }

    TextDocumentItem() = default;
    ~TextDocumentItem() = default;
    bool operator==(const TextDocumentItem&) const = default;

    TextDocumentItem& SetLanguageId(const wxString& languageId)
    {
        this->m_languageId = languageId;
        return *this;
    }
    TextDocumentItem& SetText(const wxString& text)
    {
        this->m_text = text;
        return *this;
    }
    TextDocumentItem& SetUri(const wxString& uri)
    {
        URI::FromString(uri, &m_uri);
        return *this;
    }

    TextDocumentItem& SetVersion(int version)
    {
        this->m_version = version;
        return *this;
    }
    const wxString& GetLanguageId() const { return m_languageId; }
    const wxString& GetText() const { return m_text; }
    const wxString& GetPathAsURI() const { return m_uri.GetUrl(); }
    const wxString& GetPath() const { return m_uri.GetPath(); }
    int GetVersion() const { return m_version; }
};

class WXDLLIMPEXP_CL ParameterInformation
{
    wxString m_label;
    wxString m_documentation;

public:
    ParameterInformation() = default;
    ~ParameterInformation() = default;
    bool operator==(const ParameterInformation&) const = default;
    ParameterInformation& SetDocumentation(const wxString& documentation)
    {
        this->m_documentation = documentation;
        return *this;
    }
    ParameterInformation& SetLabel(const wxString& label)
    {
        this->m_label = label;
        return *this;
    }
    const wxString& GetDocumentation() const { return m_documentation; }
    const wxString& GetLabel() const { return m_label; }
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    using Vec_t = std::vector<ParameterInformation>;
};

class WXDLLIMPEXP_CL SignatureInformation
{
    wxString m_label;
    wxString m_documentation;
    ParameterInformation::Vec_t m_parameters;

public:
    using Vec_t = std::vector<LSP::SignatureInformation>;

public:
    SignatureInformation() = default;
    ~SignatureInformation() = default;
    bool operator==(const SignatureInformation&) const = default;
    SignatureInformation& SetParameters(const ParameterInformation::Vec_t& parameters)
    {
        this->m_parameters = parameters;
        return *this;
    }
    const ParameterInformation::Vec_t& GetParameters() const { return m_parameters; }
    SignatureInformation& SetDocumentation(const wxString& documentation)
    {
        this->m_documentation = documentation;
        return *this;
    }
    SignatureInformation& SetLabel(const wxString& label)
    {
        this->m_label = label;
        return *this;
    }
    const wxString& GetDocumentation() const { return m_documentation; }
    const wxString& GetLabel() const { return m_label; }
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;
};

class WXDLLIMPEXP_CL SignatureHelp
{
    SignatureInformation::Vec_t m_signatures;
    int m_activeSignature = 0;
    int m_activeParameter = 0;

public:
    SignatureHelp() = default;
    ~SignatureHelp() = default;
    bool operator==(const SignatureHelp&) const = default;

    SignatureHelp& SetActiveParameter(int activeParameter)
    {
        this->m_activeParameter = activeParameter;
        return *this;
    }
    SignatureHelp& SetActiveSignature(int activeSignature)
    {
        this->m_activeSignature = activeSignature;
        return *this;
    }
    SignatureHelp& SetSignatures(const SignatureInformation::Vec_t& signatures)
    {
        this->m_signatures = signatures;
        return *this;
    }
    int GetActiveParameter() const { return m_activeParameter; }
    int GetActiveSignature() const { return m_activeSignature; }
    const SignatureInformation::Vec_t& GetSignatures() const { return m_signatures; }
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;
};

class WXDLLIMPEXP_CL MarkupContent
{
    wxString m_kind;
    wxString m_value;

public:
    MarkupContent() = default;
    ~MarkupContent() = default;
    bool operator==(const MarkupContent&) const = default;

    MarkupContent& SetKind(const wxString& kind)
    {
        this->m_kind = kind;
        return *this;
    }
    const wxString& GetKind() const { return m_kind; }
    MarkupContent& SetValue(const wxString& value)
    {
        this->m_value = value;
        return *this;
    }
    const wxString& GetValue() const { return m_value; }
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;
};

class WXDLLIMPEXP_CL Hover
{
    MarkupContent m_contents;
    Range m_range;

public:
    Hover() = default;
    ~Hover() = default;
    bool operator==(const Hover&) const = default;

    Hover& SetContents(const MarkupContent& contents)
    {
        this->m_contents = contents;
        return *this;
    }
    const MarkupContent& GetContents() const { return m_contents; }
    Hover& SetRange(const Range& range)
    {
        this->m_range = range;
        return *this;
    }
    const Range& GetRange() const { return m_range; }
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;
};

enum DiagnosticSeverity {
    /**
     * Reports an error.
     */
    Error = 1,
    /**
     * Reports a warning.
     */
    Warning = 2,
    /**
     * Reports an information.
     */
    Information = 3,
    /**
     * Reports a hint.
     */
    Hint = 4,
};

class WXDLLIMPEXP_CL Diagnostic
{
    Range m_range;
    wxString m_message;
    DiagnosticSeverity m_severity = DiagnosticSeverity::Error;
    // raw JSON, sent back unchanged in `codeAction`. It keeps the fields that are not parsed above: `code`,
    // `codeDescription`, `source`, `tags`, `relatedInformation` and `data`
    wxString m_json;

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    Diagnostic(const Range& range, const wxString& message)
        : m_range(range)
        , m_message(message)
    {
    }
    Diagnostic() = default;
    ~Diagnostic() = default;
    // The raw JSON is not compared
    bool operator==(const Diagnostic& other) const
    {
        return m_range == other.m_range && m_message == other.m_message && m_severity == other.m_severity;
    }

    // The setters drop the raw JSON, so ToJSON() sends the changed values
    Diagnostic& SetRange(const Range& range)
    {
        this->m_range = range;
        this->m_json.clear();
        return *this;
    }
    const Range& GetRange() const { return m_range; }
    Diagnostic& SetMessage(const wxString& message)
    {
        this->m_message = message;
        this->m_json.clear();
        return *this;
    }
    const wxString& GetMessage() const { return m_message; }
    void SetSeverity(const DiagnosticSeverity& severity)
    {
        this->m_severity = severity;
        this->m_json.clear();
    }
    const DiagnosticSeverity& GetSeverity() const { return m_severity; }
};

class WXDLLIMPEXP_CL Command
{
    wxString m_title;
    wxString m_command;
    wxString m_arguments;

public:
    void FromJSON(const JSONItem& json);

    Command() = default;
    ~Command() = default;
    bool operator==(const Command&) const = default;

    void SetTitle(const wxString& title) { this->m_title = title; }
    void SetCommand(const wxString& command) { this->m_command = command; }
    void SetArguments(const wxString& arguments) { this->m_arguments = arguments; }

    const wxString& GetTitle() const { return m_title; }
    const wxString& GetCommand() const { return m_command; }
    const wxString& GetArguments() const { return m_arguments; }
};

class WXDLLIMPEXP_CL DocumentSymbol
{
    /**
     * The name of this symbol. Will be displayed in the user interface and therefore must not be
     * an empty string or a string only consisting of white spaces.
     */
    wxString name;

    /**
     * More detail for this symbol, e.g the signature of a function.
     */
    wxString detail;

    /**
     * The kind of this symbol.
     */
    eSymbolKind kind;

    /**
     * The range enclosing this symbol not including leading/trailing whitespace but everything else
     * like comments. This information is typically used to determine if the clients cursor is
     * inside the symbol to reveal in the symbol in the UI.
     */
    Range range;

    /**
     * The range that should be selected and revealed when this symbol is being picked, e.g the name of a function.
     * Must be contained by the `range`.
     */
    Range selectionRange;

    /**
     * Children of this symbol, e.g. properties of a class.
     */
    std::vector<DocumentSymbol> children;

public:
    void FromJSON(const JSONItem& json);

    DocumentSymbol() = default;
    ~DocumentSymbol() = default;
    bool operator==(const DocumentSymbol&) const = default;

    void SetChildren(const std::vector<DocumentSymbol>& children) { this->children = children; }
    void SetDetail(const wxString& detail) { this->detail = detail; }
    void SetKind(const eSymbolKind& kind) { this->kind = kind; }
    void SetName(const wxString& name) { this->name = name; }
    void SetRange(const Range& range) { this->range = range; }
    void SetSelectionRange(const Range& selectionRange) { this->selectionRange = selectionRange; }
    const std::vector<DocumentSymbol>& GetChildren() const { return children; }
    const wxString& GetDetail() const { return detail; }
    const eSymbolKind& GetKind() const { return kind; }
    const wxString& GetName() const { return name; }
    const Range& GetRange() const { return range; }
    const Range& GetSelectionRange() const { return selectionRange; }
};

class WXDLLIMPEXP_CL SymbolInformation
{
    /**
     * The name of this symbol.
     */
    wxString name;

    /**
     * The kind of this symbol.
     */
    eSymbolKind kind;

    /**
     * The location of this symbol. The location's range is used by a tool
     * to reveal the location in the editor. If the symbol is selected in the
     * tool the range's start information is used to position the cursor. So
     * the range usually spans more then the actual symbol's name and does
     * normally include things like visibility modifiers.
     *
     * The range doesn't have to denote a node range in the sense of a abstract
     * syntax tree. It can therefore not be used to re-construct a hierarchy of
     * the symbols.
     */
    Location location;

    /**
     * The name of the symbol containing this symbol. This information is for
     * user interface purposes (e.g. to render a qualifier in the user interface
     * if necessary). It can't be used to re-infer a hierarchy for the document
     * symbols.
     */
    wxString containerName;

    /**
     * More detail for this symbol, e.g the signature of a function. For a server that answers with a flat list, this is
     * the name of the container. Not part of the protocol's SymbolInformation: filled by CodeLite.
     */
    wxString detail;

    /**
     * The range of the whole symbol (its body included). Not OK when unknown: use `location` then.
     * Not part of the protocol's SymbolInformation: filled by CodeLite.
     */
    Range enclosingRange;

    /// Depth in a DocumentSymbol tree, or -1 when the server sent a flat list.
    int depth{-1};

public:
    void FromJSON(const JSONItem& json);
    nlohmann::json ToJSON() const;

    SymbolInformation() = default;
    ~SymbolInformation() = default;
    bool operator==(const SymbolInformation&) const = default;

    void SetContainerName(const wxString& containerName) { this->containerName = containerName; }
    void SetKind(const eSymbolKind& kind) { this->kind = kind; }
    void SetLocation(const Location& location) { this->location = location; }
    void SetName(const wxString& name) { this->name = name; }
    const wxString& GetContainerName() const { return containerName; }
    const eSymbolKind& GetKind() const { return kind; }
    const Location& GetLocation() const { return location; }
    const wxString& GetName() const { return name; }
    const wxString& GetDetail() const { return detail; }
    const Range& GetEnclosingRange() const { return enclosingRange; }
    int GetDepth() const { return depth; }
    /**
     * @brief Converts a hierarchical DocumentSymbol into a flat list of SymbolInformation objects.
     *
     * This static method recursively traverses the children of the provided document symbol,
     * generating a flat representation where each symbol is annotated with its parent's name.
     *
     * @param document_symbol The source DocumentSymbol to convert.
     * @param container_name The name of the parent scope or container for the current symbol.
     * @param depth The depth of this symbol in the document tree.
     * @return A vector containing the SymbolInformation representation of the input symbol
     *         and all of its recursive children.
     */
    static std::vector<SymbolInformation>
    From(const DocumentSymbol& document_symbol, const wxString& container_name = wxEmptyString, int depth = 0);

    /**
     * @brief Creates a SymbolInformation object from a ctags symbol description.
     *
     * Converts a CTags::SymbolInfo record into the internal SymbolInformation
     * representation by mapping the symbol name, kind, and source range.
     *
     * @param ctags_symbol_info const CTags::SymbolInfo& The ctags symbol metadata to convert, including name,
     *        signature, kind, and source line information.
     *
     * @return SymbolInformation The converted symbol information object.
     */
    static SymbolInformation From(const CTags::SymbolInfo& ctags_symbol_info);
};

enum class ProgressKind {
    begin,
    report,
    end,
};

struct WXDLLIMPEXP_CL Progress {
    wxString m_token;
    wxString m_message;
    ProgressKind m_kind{ProgressKind::begin};
    double m_percentage{0.0};
    /**
     * @brief Creates a Progress object from a JSON representation.
     *
     * @details Parses the expected "params.value" structure from the given JSON object and
     * returns a populated Progress instance when the required fields are present and the
     * "kind" value is one of the supported progress kinds. If any required field is missing
     * or the kind is unrecognized, the function returns std::nullopt.
     *
     * @param json const JSONItem& The JSON object to parse, expected to contain "params",
     *        "params.value", "params.value.kind", "params.value.message",
     *        "params.value.percentage", and "params.token" fields.
     *
     * @return std::optional<Progress> A populated Progress object on success, or std::nullopt
     *         if the JSON does not match the expected format.
     */
    static std::optional<Progress> FromJSON(const JSONItem& json);
    /**
     * @brief Formats the progress state into a human-readable message string.
     *
     * Builds a message from the current token and message text, and appends the
     * percentage when this progress entry represents a report. This method does not
     * modify the object state.
     *
     * @return wxString The formatted message string.
     */
    wxString GetMessage() const
    {
        wxString message;
        message.reserve(256);
        message << "[" << m_token << "] " << m_message;
        switch (m_kind) {
        case LSP::ProgressKind::report:
            message << ". Progress: " << m_percentage << "%";
            break;
        case LSP::ProgressKind::end:
            message << ". Completed.";
            break;
        case LSP::ProgressKind::begin:
            message << ". Started...";
            break;
        }
        return message;
    }
};

/// Initialise the library
WXDLLIMPEXP_CL void Initialise();

/// convert native file path to URI
WXDLLIMPEXP_CL wxString FileNameToURI(const wxString& filename);

/// Return the log handle of this library
WXDLLIMPEXP_CL clModuleLogger& GetLogHandle();

/// One change of a `WorkspaceEdit`: text edits for a file, or a resource operation (create, rename, delete)
struct WXDLLIMPEXP_CL WorkspaceEditChange {
    enum class Kind { kEdit, kCreate, kRename, kDelete };

    Kind kind = Kind::kEdit;
    wxString path;     // the file to edit, create or delete, or the old path of a rename
    wxString new_path; // rename only
    std::vector<LSP::TextEdit> edits;
    bool overwrite = false;
    bool ignore_if_exists = false; // create and rename. `overwrite` wins
};

/// The changes of a `WorkspaceEdit`. They must be applied in this order: the edits that follow a rename use the
/// new path
using WorkspaceEditChangeList = std::vector<WorkspaceEditChange>;

/// Parse a `WorkspaceEdit`, for example the "result" of `textDocument/rename`
WXDLLIMPEXP_CL WorkspaceEditChangeList ParseWorkspaceEdit(const JSONItem& result);

/// An item from a `textDocument/codeAction` response. The server can reply with `CodeAction` literals or with
/// plain `Command`s. A plain `Command` is stored as a code action that only has a command.
class WXDLLIMPEXP_CL CodeAction
{
    wxString m_title;
    wxString m_kind;
    bool m_isPreferred = false;
    wxString m_disabledReason;
    WorkspaceEditChangeList m_edit;
    std::optional<Command> m_command;
    bool m_hasEdit = false;
    bool m_hasData = false; // the "data" itself is kept in `m_json`
    wxString m_json;        // raw JSON, sent back to the server in `codeAction/resolve`

public:
    void FromJSON(const JSONItem& json);

    CodeAction() = default;
    ~CodeAction() = default;

    const wxString& GetTitle() const { return m_title; }
    const wxString& GetKind() const { return m_kind; }
    bool IsPreferred() const { return m_isPreferred; }
    bool IsDisabled() const { return !m_disabledReason.empty(); }
    const wxString& GetDisabledReason() const { return m_disabledReason; }
    const WorkspaceEditChangeList& GetEdit() const { return m_edit; }
    const std::optional<Command>& GetCommand() const { return m_command; }
    const wxString& GetJSON() const { return m_json; }
    /// The server left out the edit and must fill it in with `codeAction/resolve`
    bool NeedsResolve() const { return !m_hasEdit && m_hasData; }
};

} // namespace LSP
