#pragma once

#include "CodeLiteRemoteHelper.hpp"
#include "LSP/LSPEvent.h"
#include "LSP/LanguageServerProtocol.h"
#include "LSP/basic_types.h"
#include "LanguageServerEntry.h"
#include "clWorkspaceEvent.hpp"
#include "cl_command_event.h"
#include "codelite_exports.h"
#include "database/entry.h"

#include <memory>
#include <unordered_set>
#include <vector>
#include <wx/event.h>
#include <wx/utils.h>
#include <wx/weakref.h>
#include <wx/window.h>

namespace LSP
{
class WXDLLIMPEXP_SDK Manager : public wxEvtHandler
{
public:
    using Ptr_t = std::shared_ptr<Manager>;
    enum class LogLevel {
        Error = 1,
        Warning = 2,
        Info = 3,
    };

    static LogLevel LogLevelFromInt(int level)
    {
        switch (level) {
        case 1:
            return LogLevel::Error;
        case 2:
            return LogLevel::Warning;
        default:
            return LogLevel::Info;
        }
    }

    void StartServer(const LanguageServerEntry& entry);
    void RestartServer(const wxString& name);

    void StopServer(const wxString& entry);
    void DeleteServer(const wxString& name);

    void StopAll(const std::unordered_set<wxString>& languages = {});
    void StartAll(const std::unordered_set<wxString>& languages = {});

    void RestartAll(const std::unordered_set<wxString>& languages = {})
    {
        wxBusyCursor bc{};
        StopAll(languages);
        StartAll(languages);
    }

    void ClearAllDiagnostics();
    void SetWorkspaceType(FileExtManager::FileType type);

    /**
     * @brief convert LSP::SignatureHelp class to TagEntryPtrVector_t
     */
    void LSPSignatureHelpToTagEntries(TagEntryPtrVector_t& tags, const LSP::SignatureHelp& sighelp);
    /**
     * @brief restart language servers associated with a given languages
     */
    void Reload(const std::unordered_set<wxString>& languages = {});
    LanguageServerProtocol::Ptr_t GetServerForEditor(const IEditor& editor);
    LanguageServerProtocol::Ptr_t GetServerByName(const wxString& name);
    LanguageServerProtocol::Ptr_t GetServerForLanguage(const wxString& lang);
    LanguageServerProtocol::Ptr_t GetServerForFileType(FileExtManager::FileType file_type);
    void ClearRestartCounters();
    static Manager& GetInstance();
    void Initialise();

    //----------------------------
    // Completion API.
    //----------------------------

    /**
     * @brief Shows an outline view for the specified editor using the LSP server.
     *
     * Retrieves the LSP server associated with @c editor. If the server exists and
     * supports document symbols, it requests the symbols for both quick‑outline and
     * outline‑view contexts and displays the result via @c ShowQuickOutlineDialog.
     *
     * If no server is available or document symbols are unsupported, a
     * @c wxEVT_CC_SHOW_QUICK_OUTLINE event is queued so that other components can
     * handle the request.
     *
     * @param editor Pointer to the editor for which the outline view should be displayed.
     */
    void ShowOutlineView(IEditor* editor);

    /**
     * @brief ask the server to fill in the empty docblock at the caret (`textDocument/onTypeFormatting` with a
     * newline). The edits are applied when the reply arrives, unless the editor was changed meanwhile
     * @return false when the request was not sent (no server, or it does not format on a newline)
     */
    bool GenerateDocBlock(IEditor* editor);

    /**
     * @brief Attempts to locate the definition of the symbol under the caret in the given editor.
     *
     * The function first validates the @a editor pointer, then retrieves the appropriate LSP
     * server for the editor. If no server is available or the server does not support the
     * Document Symbols capability, the lookup is delegated to the traditional code‑completion
     * mechanism by posting a @c wxEVT_CC_FIND_SYMBOL event containing the word at the caret,
     * its position, and the file name.
     *
     * If a suitable server is found, the request is forwarded to the server via
     * @c server->FindDefinition(*editor). When the caret is on a document link (for example the file of an
     * @c include statement), the link is opened instead.
     *
     * @param editor Pointer to the editor instance where the symbol lookup should be performed.
     */
    void FindSymbol(IEditor* editor);

    /**
     * @brief return the document link at `pos` in the editor, from the links of the last reply
     * When the editor text changed since then, new links are requested and nothing is returned. The next call
     * after the reply arrives finds them
     */
    std::optional<LSP::DocumentLink> GetDocumentLinkAt(IEditor* editor, int pos);

    /**
     * @brief open the target of a document link: a file in an editor, a web page in the browser
     */
    void OpenDocumentLink(const LSP::DocumentLink& link);

    /**
     * @brief Finds the declaration of a symbol in the given editor.
     *
     * This function attempts to find the declaration of a symbol at the current
     * cursor position in the specified editor. If no language server is available
     * for the editor, it fires a code completion event to handle the request
     * through alternative means.
     *
     * @param editor The editor instance to search for declarations in
     */
    void FindDeclaration(IEditor* editor);

    /**
     * @brief Initiates code completion for the specified editor.
     *
     * Attempts to obtain an LSP server for the given editor and request code
     * completion. If no server is available or the cursor is inside a comment,
     * a fallback simple word‑completion event is triggered. The method also
     * ensures the editor's control currently has focus before delegating to the
     * server.
     *
     * @param editor Pointer to the editor where completion is requested. Must not be nullptr.
     * @param kind   The trigger kind indicating how the completion was invoked (e.g., user‑initiated).
     */
    void CodeComplete(IEditor* editor, LSP::CompletionItem::eTriggerKind kind);

    /**
     * @brief Displays a function call tip (parameter hint) for the specified editor.
     *
     * The method obtains the appropriate language server for the editor. If a server
     * is available and the caret is not within a comment, the request is forwarded to
     * the server via `server->FunctionHelp(*editor)`. Otherwise, it falls back to the
     * legacy code‑completion system by emitting a `clCodeCompletionEvent` containing
     * the word at the caret, the current cursor position, and the file name.
     *
     * @param editor Pointer to the `IEditor` instance for which the call tip is requested.
     *               Must be non‑null; the function returns immediately if the pointer is invalid.
     */
    void FunctionCalltip(IEditor* editor);

    /**
     * @brief Shows a hover tooltip (type information tip) for the given editor.
     *
     * This function checks the validity of the provided @c IEditor pointer and ensures
     * that the current cursor position is not inside a comment. It then attempts to
     * obtain a code‑completion server associated with the editor. If a server is
     * available, the request is delegated to the server's @c HoverTip method.
     * Otherwise, a @c clCodeCompletionEvent of type @c wxEVT_CC_TYPEINFO_TIP is
     * created and queued, providing basic type‑info tooltip data.
     *
     * @param editor Pointer to the @c IEditor instance for which the hover tip
     *               should be displayed. Must not be @c nullptr.
     *
     * @note The function performs early returns if the editor pointer is invalid
     *       or if the cursor is currently inside a comment block.
     *
     * @return void
     */
    void HoverTip(IEditor* editor);

    /**
     * @brief Requests semantic token information for the given editor.
     *
     * This function retrieves the language server associated with the provided editor.
     * If no server is available, it dispatches a semantic highlighting event as a fallback.
     * Otherwise, it opens the editor on the server and sends a request to obtain semantic tokens.
     *
     * @param editor Pointer to the editor instance for which semantic tokens are requested.
     *
     * @note *Semantic tokens* are a standardized way for a language server to convey **fine‑grained, language‑aware
     * syntax‑highlighting information** to an editor (the LSP client).
     */
    void SemanticTokens(IEditor* editor);

    /**
     * @brief Sends a workspace symbols request to the appropriate language server.
     *
     * Retrieves the language server handling workspace files, verifies its existence,
     * and forwards a workspace symbols request using the provided filter string.
     *
     * @param filter The filter string used to constrain the workspace symbols search.
     */
    void WorkspaceSymbols(const wxString& filter);

    /**
     * @brief Initiates a lookup for the header file of the symbol under the caret in the given editor.
     *
     * The function first validates that {@code editor} is not {@code nullptr}. It then attempts to
     * retrieve a language server associated with the editor via {@code GetServerForEditor}. If a
     * server is available, the request is delegated to {@code server->FindDeclaration(*editor, true)}.
     * Otherwise, a {@code clCodeCompletionEvent} of type {@code wxEVT_CC_FIND_HEADER_FILE} is
     * constructed, populated with the word at the caret and the editor's file path, and dispatched
     * through {@code EventNotifier::Get()->ProcessEvent}. This allows other components to handle
     * the header search.
     *
     * @param editor Pointer to the {@link IEditor} instance used to obtain the current word and file
     *               path. Must be a valid (non‑null) pointer.
     */
    void FindHeaderFile(IEditor* editor);
    /**
     * @brief Requests document symbols from the LSP server for the given editor.
     *
     * This method validates the editor pointer, obtains the associated LSP server,
     * ensures that the server supports the Document Symbols capability, and then
     * sends a DocumentSymbols request for the outline view. A status message is
     * shown while the request is in progress.
     *
     * @param editor Pointer to the editor for which symbols are requested. Must not be `nullptr`.
     * @param cb Callback function that will be invoked with an `LSPEvent` containing the result of the request.
     *
     * @return `true` if the request was successfully dispatched, `false` if any of the
     *         pre‑conditions failed (e.g., `editor` is `nullptr`, no server is
     *         available, or the server does not support document symbols).
     */
    bool RequestSymbolsForEditor(IEditor* editor, LSP::ResponseCallback cb);

    /**
     * @brief Logs a message through the configured log sink.
     *
     * Forwards the supplied server name, message, and log level to the active
     * log sink if one is installed. If no log sink is configured, the function
     * returns immediately and does nothing.
     *
     * @param server_name const wxString& The name of the server associated with the log entry.
     * @param message const wxString& The log message to record.
     * @param level Manager::LogLevel The severity or category of the log message.
     *
     * @return void This function does not return a value.
     */
    void LogMessage(const wxString& server_name, const wxString& message, Manager::LogLevel level)
    {
        if (!m_logsink) {
            return;
        }
        m_logsink(server_name, message, level);
    }

    void SetLogSink(std::function<void(const wxString, const wxString&, Manager::LogLevel)> logsink)
    {
        m_logsink = std::move(logsink);
    }

protected:
    void OnSignatureHelp(LSPEvent& event);
    void OnHover(LSPEvent& event);
    void OnSymbolFound(LSPEvent& event);
    void OnCompletionReady(LSPEvent& event);
    void OnReparseNeeded(LSPEvent& event);
    void OnRestartNeeded(LSPEvent& event);
    void OnLSPInitialized(LSPEvent& event);
    void OnMethodNotFound(LSPEvent& event);
    void OnWorkspaceClosed(clWorkspaceEvent& event);
    void OnFileSaved(clCommandEvent& event);
    void OnWorkspaceOpen(clWorkspaceEvent& event);
    void OnCompileCommandsGenerated(clCommandEvent& event);
    void OnSetDiagnostics(LSPEvent& event);
    void OnClearDiagnostics(LSPEvent& event);
    void OnShowQuickOutlineDlg(LSPEvent& event);
    void OnOulineViewSymbols(LSPEvent& event);
    void OnSemanticTokens(LSPEvent& event);
    void OnDocumentSymbolsForHighlight(LSPEvent& event);
    void OnBuildEnded(clBuildEvent& event);
    void OnOpenResourceShowing(clOpenResourceEvent& event);
    void OnEditorClosed(clCommandEvent& event);
    void OnAllEditorsClosed(wxCommandEvent& event);
    void OnActiveEditorChanged(wxCommandEvent& event);
    void OnWorkspaceScanCompleted(clWorkspaceEvent& event);
    void OnMarginClicked(clEditorEvent& event);
    void OnCodeActionAvailable(LSPEvent& event);
    void OnCodeActionResolved(LSPEvent& event);
    void OnApplyEdits(LSPEvent& event);
    void OnTypeFormatted(LSPEvent& event);
    void OnDocumentLinks(LSPEvent& event);
    void OnGoinDown(clCommandEvent& event);

    void OnRenameSymbol(wxCommandEvent& event);
    void OnFindReferences(wxCommandEvent& event);
    void OnCodeActions(wxCommandEvent& event);
    void OnOpenDocumentLink(wxCommandEvent& event);

    /**
     * @brief open the location in an editor, and update the navigation (back / forward)
     */
    void OpenLocation(const LSP::Location& location);

    /**
     * @brief ask for the document links of the editor
     * @param openAt open the link at this position when the reply arrives, else go to the definition
     * @return false when the request was not sent
     */
    bool RequestDocumentLinks(IEditor* editor, const std::optional<LSP::Position>& openAt = std::nullopt);

    /**
     * @brief return the document links of the editor, or nullptr when they are out of date (the editor text
     * changed since the last reply). Out of date links are requested again
     */
    const std::vector<LSP::DocumentLink>* GetDocumentLinks(IEditor* editor);

    void ShowQuickOutlineDialog(const LSPEvent& event);

    /**
     * @brief apply the edit of a code action, then send its command to the server
     */
    void ApplyCodeAction(const wxString& filepath, const LSP::CodeAction& action);

    /**
     * @brief apply a workspace edit, in order. Stops at the first change that fails
     * @param prompt ask the user before changing the files
     * @param failure_reason set when the edit was not (fully) applied
     * @return true when every change was applied
     */
    bool ApplyEdits(const LSP::WorkspaceEditChangeList& changes, bool prompt, wxString* failure_reason);

    /**
     * @brief find an editor either by local or remote path
     */
    IEditor* FindEditor(const wxString& path) const;
    IEditor* FindEditor(const LSPEvent& event) const;

    void DiscoverWorkspaceType();
    void UpdateNavigationBar();

    Manager();
    ~Manager() override;

    struct CrashInfo {
        size_t times{0};
        time_t last_crash{0};
    };

    std::unordered_map<wxString, LanguageServerProtocol::Ptr_t> m_servers;
    std::unordered_map<wxString, CrashInfo> m_restartCounters;
    std::unordered_map<wxString, std::vector<LSP::SymbolInformation>> m_symbols_to_file_cache;
    /// the last diagnostics per file (remote or local path). The editor keeps only one per line
    std::unordered_map<wxString, std::vector<LSP::Diagnostic>> m_diagnostics;
    /// files that wait for a docblock (remote or local path), with the hash of the text that was sent
    std::unordered_map<wxString, size_t> m_pendingDocBlocks;
    struct DocumentLinks {
        wxUint64 modification_count = 0;
        std::vector<LSP::DocumentLink> links;
    };
    /// the document links per file (remote or local path), with the editor modification count they are for
    std::unordered_map<wxString, DocumentLinks> m_documentLinks;
    /// files with a document link request in flight (remote or local path), with the editor modification count that
    /// was sent
    std::unordered_map<wxString, wxUint64> m_pendingDocumentLinks;
    /// The quick outline dialog, while it is open (it destroys itself)
    wxWeakRef<wxWindow> m_quick_outline_dlg;
    std::unique_ptr<CodeLiteRemoteHelper> m_remoteHelper;
    bool m_shutdown_in_progress{false};
    std::function<void(const wxString, const wxString&, Manager::LogLevel)> m_logsink{nullptr};
};
} // namespace LSP