#pragma once

#include "LSP/basic_types.h"
#include "codelite_exports.h"
#include "lsp_UI.hpp"

#include <map>
#include <utility>
#include <vector>
#include <wx/arrstr.h>
#include <wx/bmpbndl.h>

/**
 * @brief The outline of a file, in a dialog at the top of its editor: a search box above the list of its symbols, each
 * with its detail (a signature, a type) and its kind. The symbol that holds the caret is selected when it opens. While
 * something is typed, the list has only the symbols that fit all the words, without indentation. Up / Down / Page Up /
 * Page Down move in the list, Enter goes to the symbol and Esc closes. It has no buttons.
 *
 * Create it with `new`: it shows itself and destroys itself when done (or when another window gets the focus).
 */
class WXDLLIMPEXP_SDK LSPOutlineViewDlg : public LSPOutlineViewDlgBase
{
public:
    /// `parent` is the editor control: the dialog is placed over its client area. `symbols` are in the order of the
    /// file. `caretLine` (from 0) selects the symbol that holds it.
    LSPOutlineViewDlg(wxWindow* parent, std::vector<LSP::SymbolInformation> symbols, int caretLine);
    ~LSPOutlineViewDlg() override = default;

private:
    void BindEvents();
    /// At the top of the client area of `parent`, centred horizontally, half of its width and half of its height
    void PlaceOver(const wxWindow* parent);
    /// The depth of each symbol in the outline, from the names of the containers
    void ComputeDepths();
    /// The words of the search box, in lower case
    wxArrayString GetPatterns() const;
    /// Fill the list with the symbols that fit what is typed
    void FillList();
    void AutoSizeColumns();
    /// Select the row and scroll to it. Does nothing when there is no such row
    void ShowRow(int row);
    /// The index of the innermost symbol that holds `line`, else of the last symbol before it, else 0
    int FindRowAtLine(int line) const;
    /// The icon of the kind of `symbol`, with space in front of it for `depth`
    wxBitmapBundle GetSymbolIcon(const LSP::SymbolInformation& symbol, int depth);
    wxBitmapBundle MakeIndentedIcon(const wxBitmapBundle& icon, int depth) const;
    void AppendSymbol(size_t index, int depth);
    /// The symbol of the selected row, nullptr when there is none
    const LSP::SymbolInformation* GetSelectedSymbol() const;
    void MoveSelection(int delta);
    /// How many rows the key moves the selection (0: not a key that moves)
    int GetMoveDelta(const wxKeyEvent& event) const;
    bool HandleKey(const wxKeyEvent& event);
    void AcceptSelection();
    /// Go to the selected symbol (if `accept`) and end the dialog. Only the first call does something
    void Finish(bool accept);
    void GotoSymbol(const LSP::SymbolInformation& symbol);

    void OnText(wxCommandEvent& event);
    void OnCharHook(wxKeyEvent& event);
    void OnActivate(wxActivateEvent& event);
    void OnClose(wxCloseEvent& event);
    void OnListSize(wxSizeEvent& event);
    void OnItemActivated(wxDataViewEvent& event);

    std::vector<LSP::SymbolInformation> m_symbols;
    std::vector<int> m_depths;
    bool m_done{false};
    /// Cache of the indented icons, by icon name and depth: many symbols share one
    std::map<std::pair<wxString, int>, wxBitmapBundle> m_indentedIcons;
};
